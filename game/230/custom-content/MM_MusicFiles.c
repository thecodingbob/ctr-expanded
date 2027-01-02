#include <platform/music/music_job.h>
#include <platform/music/music_stream.h>
#include <platform/music/music_assignments.h>
#include <platform/native_folder_dialog.h>
#include <platform/custom-tracks/native_track_library.h>
#include "../menu-helpers/MM_ContentMenu.c"

enum MusicFilesPage
{
	FILES_CLOSED, FILES_SCAN, FILES_PICK, FILES_COPY, FILES_REVIEW, FILES_RESULT,
	FILES_LIST, FILES_DETAIL, FILES_LOOP_WAIT, FILES_LOOP_EDITOR, FILES_DELETE, FILES_RELEASE
};
enum MusicFilesAction { FILES_CANCEL, FILES_ACCEPT, FILES_SAVE, FILES_REMOVE };
enum MusicField { FILES_SONG, FILES_INCLUDE, FILES_NAME, FILES_AUTHOR, FILES_GAIN, FILES_FORMAT, FILES_LOOP, FILES_DELETE_ROW, FILES_SUBMIT };

struct MusicFileRow
{
	struct MusicSource *source;
	uint64_t song, bank;
	enum MusicFormat format;
};

struct MusicEdit
{
	struct MusicImport *job;
	const struct MusicCatalog *review;
	bool included, duplicate;
	int gainDb;
	struct MusicLoopPoints loop;
	char name[NATIVE_TEXT_EDIT_MAX], author[NATIVE_TEXT_EDIT_MAX];
};

static struct
{
	enum MusicFilesPage page;
	enum MusicFilesAction action;
	struct MusicCatalog owned;
	struct MusicCatalog *catalog;
	struct MusicFileRow *rows;
	struct MusicStreamInfo stream;
	struct MusicLoopPoints points;
	s16 loopRow;
	struct MusicEdit *batch, detail;
	struct FullScreenMenu_Scroll scroll;
	s16 index, choice;
	int count, message, capacity, current, included;
	bool manage, editing, preview, used, failed;
	uint64_t selected;
} s_musicFiles;

static const enum MusicField s_reviewFields[] = {FILES_SONG, FILES_INCLUDE, FILES_NAME, FILES_AUTHOR, FILES_GAIN, FILES_FORMAT, FILES_LOOP, FILES_SUBMIT};
static const enum MusicField s_detailFields[] = {FILES_NAME, FILES_AUTHOR, FILES_GAIN, FILES_FORMAT, FILES_LOOP, FILES_DELETE_ROW, FILES_SUBMIT};

static struct MusicEdit *MusicFiles_Edit(void)
{
	return s_musicFiles.manage ? &s_musicFiles.detail : &s_musicFiles.batch[s_musicFiles.index];
}

static void MusicFiles_Load(struct MusicEdit *edit, const struct MusicSource *source)
{
	edit->gainDb = source->gainDb;
	edit->loop = source->loop;
	SDL_strlcpy(edit->name, source->name, sizeof(edit->name));
	SDL_strlcpy(edit->author, source->author ? source->author : "", sizeof(edit->author));
	if (!source->author)
	{
		char *ext = strrchr(edit->name, '.');
		if (ext) { *ext = 0; }
	}
}

static void MusicFiles_Reset(void)
{
	if (s_musicFiles.page == FILES_CLOSED) { return; }
	if (s_musicFiles.editing) { NativeTextEdit_Close(); }
	if (s_musicFiles.preview) { MusicPreview_Restore(); }
	if (!s_musicFiles.manage)
	{
		MusicJob_Shutdown();
		for (int i = s_musicFiles.current; i < s_musicFiles.count; i++) { MusicImport_Discard(s_musicFiles.batch[i].job); }
		SDL_free(s_musicFiles.batch);
	}
	if (s_musicFiles.catalog == &s_musicFiles.owned) { MusicLibrary_Return(&s_musicFiles.owned); }
	SDL_free(s_musicFiles.rows);
	SDL_zero(s_musicFiles);
}

static void MusicFiles_Open(bool manage, struct MusicCatalog *borrowed)
{
	s_musicFiles.manage = manage;
	s_musicFiles.catalog = borrowed;
	s_musicFiles.page = FILES_SCAN;
}

static void MusicFiles_Index(void)
{
	const struct MusicCatalog *catalog = s_musicFiles.catalog;
	int count = 0;
	for (size_t i = 0; i < catalog->count; i++)
	{
		for (const struct MusicSource *s = catalog->songs[i].sources; s; s = s->next)
		{
			if (s->origin == MUSIC_FILE && count < INT16_MAX) { count++; }
		}
	}
	s_musicFiles.page = FILES_LIST;
	s_musicFiles.count = 0;
	if (!count) { return; }
	s_musicFiles.rows = SDL_calloc(count, sizeof(*s_musicFiles.rows));
	if (!s_musicFiles.rows) { s_musicFiles.message = LNG_EXPANDED_JB_FAILED; return; }
	for (size_t i = 0; i < catalog->count && s_musicFiles.count < count; i++)
	{
		const struct MusicEntry *song = &catalog->songs[i];
		for (struct MusicSource *s = song->sources; s && s_musicFiles.count < count; s = s->next)
		{
			if (s->origin != MUSIC_FILE) { continue; }
			s_musicFiles.rows[s_musicFiles.count++] = (struct MusicFileRow){s, song->id, song->bankId, song->format};
		}
	}
	FullScreenMenu_FollowScroll(&s_musicFiles.scroll, &s_musicFiles.index, count);
}

static void MusicFiles_Result(int message)
{
	s_musicFiles.page = FILES_RESULT;
	s_musicFiles.message = message;
}

static void MusicFiles_Start(void)
{
	s_musicFiles.message = 0;
	if (MusicJob_Start(NativeFolderDialog_Path())) { s_musicFiles.page = FILES_COPY; }
	else { MusicFiles_Result(LNG_EXPANDED_JB_FAILED); }
}

static void MusicFiles_Preview(void)
{
	const struct MusicEdit *edit = MusicFiles_Edit();
	const struct MusicFileRow *row = s_musicFiles.manage ? &s_musicFiles.rows[s_musicFiles.index] : NULL;
	const struct MusicEntry *song = row ? NULL : &edit->review->songs[0];
	struct MusicSource source = row ? *row->source : *song->sources;
	source.loop = edit->loop;
	source.gainDb = edit->gainDb;
	struct MusicPlayback *p = MusicPlayback_PreviewFile(row ? row->song : song->id, row ? row->format : song->format, source);
	if (!p || !MusicPreview_Play(p))
	{
		MusicPlayback_Free(p);
		if (s_musicFiles.preview) { MusicPreview_Restore(); }
		s_musicFiles.preview = false;
		s_musicFiles.message = LNG_EXPANDED_JB_FAILED;
		return;
	}
	s_musicFiles.preview = true;
}

static void MusicFiles_Next(void)
{
	if (NativeFileDialog_Next()) { MusicFiles_Start(); }
	else if (s_musicFiles.count)
	{
		s_musicFiles.page = FILES_REVIEW;
		s_musicFiles.message = 0;
		MusicFiles_Preview();
	}
	else { MusicFiles_Reset(); }
}

static void MusicFiles_Append(const struct MusicCatalog *review, bool duplicate)
{
	if (s_musicFiles.count == s_musicFiles.capacity)
	{
		int capacity = SDL_min(INT16_MAX, SDL_max(4, s_musicFiles.capacity * 2));
		struct MusicEdit *batch = capacity > s_musicFiles.count ?
		    SDL_realloc(s_musicFiles.batch, capacity * sizeof(*batch)) : NULL;
		if (!batch) { MusicJob_Shutdown(); MusicFiles_Result(LNG_EXPANDED_JB_FAILED); return; }
		s_musicFiles.batch = batch;
		s_musicFiles.capacity = capacity;
	}
	for (int i = 0; i < s_musicFiles.count; i++)
	{
		if (s_musicFiles.batch[i].review->songs[0].id == review->songs[0].id)
		{
			MusicJob_Shutdown();
			MusicFiles_Next();
			return;
		}
	}
	struct MusicEdit *edit = &s_musicFiles.batch[s_musicFiles.count++];
	*edit = (struct MusicEdit){.job = MusicJob_TakeReview(), .review = review, .duplicate = duplicate,
	                           .included = !duplicate || s_musicFiles.catalog != &s_musicFiles.owned};
	if (edit->included) { s_musicFiles.included++; }
	MusicFiles_Load(edit, review->songs[0].sources);
	MusicFiles_Next();
}

static void MusicFiles_Release(enum MusicFilesAction action)
{
	s_musicFiles.action = action;
	s_musicFiles.page = FILES_RELEASE;
	if (s_musicFiles.preview) { MusicPreview_Restore(); }
}

static struct MusicFileMetadata MusicFiles_Metadata(const struct MusicEdit *edit)
{
	return (struct MusicFileMetadata){edit->name, edit->author, edit->gainDb, edit->loop};
}

static void MusicFiles_Finish(void)
{
	if (s_musicFiles.preview && MusicPreview_Busy()) { return; }
	s_musicFiles.preview = false;
	if (s_musicFiles.manage)
	{
		struct MusicSource *source = s_musicFiles.rows[s_musicFiles.index].source;
		const struct MusicEdit *edit = &s_musicFiles.detail;
		bool ok = s_musicFiles.action == FILES_REMOVE ? MusicFile_Delete(source) :
		          MusicFile_Save(source, MusicFiles_Metadata(edit));
		if (!ok)
		{
			s_musicFiles.message = LNG_EXPANDED_JB_FAILED;
			s_musicFiles.page = FILES_DETAIL;
			MusicFiles_Preview();
			return;
		}
		if (s_musicFiles.action != FILES_REMOVE)
		{
			s_musicFiles.page = FILES_LIST;
			return;
		}
		SDL_free(s_musicFiles.rows);
		s_musicFiles.rows = NULL;
		MusicLibrary_Return(&s_musicFiles.owned);
		s_musicFiles.catalog = NULL;
		s_musicFiles.page = FILES_SCAN;
		return;
	}

	if (s_musicFiles.action == FILES_CANCEL) { MusicFiles_Reset(); return; }
	struct MusicEdit *edit = &s_musicFiles.batch[s_musicFiles.current++];
	if (edit->included)
	{
		uint64_t id = edit->review->songs[0].id;
		if (MusicFile_Import(edit->job, s_musicFiles.catalog, MusicFiles_Metadata(edit))) { s_musicFiles.selected = id; }
		else { s_musicFiles.failed = true; }
	}
	else { MusicImport_Discard(edit->job); }
	edit->job = NULL;
	if (s_musicFiles.current < s_musicFiles.count) { return; }
	if (s_musicFiles.failed) { MusicFiles_Result(LNG_EXPANDED_JB_FAILED); }
	else if (s_musicFiles.selected && s_musicFiles.catalog == &s_musicFiles.owned) { MusicFiles_Result(LNG_EXPANDED_JB_DONE); }
	else { MusicFiles_Result(0); }
}

static enum MusicFormat MusicFiles_Format(void)
{
	return s_musicFiles.manage ? s_musicFiles.rows[s_musicFiles.index].format : MusicFiles_Edit()->review->songs[0].format;
}

static enum MusicField MusicFiles_Field(int row)
{
	const enum MusicField *fields = s_musicFiles.manage ? s_detailFields : s_reviewFields;
	return fields[row];
}

static int MusicFiles_FieldCount(void)
{
	return s_musicFiles.manage ? len(s_detailFields) : len(s_reviewFields);
}

#include "../music/MM_MusicLoop.c"

static void MusicFiles_Editor(u32 buttons)
{
	struct MusicEdit *edit = MusicFiles_Edit();
	if (s_musicFiles.editing)
	{
		char *value = MusicFiles_Field(s_musicFiles.choice) == FILES_NAME ? edit->name : edit->author;
		char text[NATIVE_TEXT_EDIT_MAX];
		if (ContentMenu_PollTextEdit(&s_musicFiles.editing, text, sizeof(text)))
		{
			char *start = text;
			while (*start && SDL_isspace((unsigned char)*start)) { start++; }
			size_t length = strlen(start);
			while (length && SDL_isspace((unsigned char)start[length - 1])) { start[--length] = 0; }
			if (length || value == edit->author) { SDL_strlcpy(value, start, sizeof(edit->name)); }
			else { s_musicFiles.message = LNG_EXPANDED_JB_FAILED; }
		}
		return;
	}
	if (buttons) { s_musicFiles.message = 0; }
	if (FullScreenMenu_Back(buttons))
	{
		if (s_musicFiles.manage)
		{
			if (s_musicFiles.preview) { MusicPreview_Restore(); }
			s_musicFiles.preview = false;
			s_musicFiles.page = FILES_LIST;
		}
		else { MusicFiles_Release(FILES_CANCEL); }
		return;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &s_musicFiles.choice, MusicFiles_FieldCount());
	enum MusicField field = MusicFiles_Field(s_musicFiles.choice);
	int direction = FullScreenMenu_ChoiceDirection(buttons);
	if (field == FILES_LOOP)
	{
		if (!edit->duplicate && FullScreenMenu_Confirm(buttons)) { MusicLoop_Open(); }
		return;
	}
	if (field == FILES_GAIN)
	{
		int db = buttons & BTN_SQUARE ? 0 : SDL_clamp(edit->gainDb + direction, -MUSIC_GAIN_DB_LIMIT, MUSIC_GAIN_DB_LIMIT);
		if (edit->duplicate || db == edit->gainDb) { return; }
		edit->gainDb = db;
		if (s_musicFiles.preview) { MusicPreview_SetGain(db); }
		FullScreenMenu_PlayChoiceSound(buttons);
		return;
	}
	if (field == FILES_SONG || field == FILES_INCLUDE)
	{
		if (!direction) { return; }
		if (field == FILES_SONG)
		{
			int next = FullScreenMenu_CycleChoice(s_musicFiles.index, s_musicFiles.count, direction);
			if (next != s_musicFiles.index)
			{
				s_musicFiles.index = next;
				MusicFiles_Preview();
			}
		}
		else if (!edit->duplicate || s_musicFiles.catalog != &s_musicFiles.owned)
		{
			edit->included = !edit->included;
			s_musicFiles.included += edit->included ? 1 : -1;
		}
		FullScreenMenu_PlayChoiceSound(buttons);
		return;
	}
	if (!FullScreenMenu_Confirm(buttons)) { return; }
	if (field == FILES_NAME || field == FILES_AUTHOR)
	{
		if (edit->duplicate) { return; }
		s_musicFiles.editing = ContentMenu_BeginTextEdit(field == FILES_NAME ? edit->name : edit->author, sizeof(edit->name));
		if (!s_musicFiles.editing) { s_musicFiles.message = LNG_EXPANDED_TRACKS_EDITOR_FAILED; }
	}
	else if (field == FILES_DELETE_ROW)
	{
		const struct MusicFileRow *row = &s_musicFiles.rows[s_musicFiles.index];
		s_musicFiles.used = MusicAssignments_Uses(row->song, row->bank);
		s_musicFiles.page = FILES_DELETE;
	}
	else if (field == FILES_SUBMIT)
	{
		if (!s_musicFiles.manage && !s_musicFiles.included) { return; }
		MusicFiles_Release(s_musicFiles.manage ? FILES_SAVE : FILES_ACCEPT);
	}
}

static void MusicFiles_Manage(u32 buttons)
{
	if (s_musicFiles.page == FILES_DELETE)
	{
		if (FullScreenMenu_Back(buttons)) { s_musicFiles.page = FILES_DETAIL; }
		else if (FullScreenMenu_Confirm(buttons)) { MusicFiles_Release(FILES_REMOVE); }
		return;
	}
	if (FullScreenMenu_Back(buttons)) { MusicFiles_Reset(); return; }
	if (!s_musicFiles.count) { return; }
	FullScreenMenu_NavTapped(buttons, &s_musicFiles.scroll, &s_musicFiles.index, s_musicFiles.count);
	if (!FullScreenMenu_Confirm(buttons)) { return; }
	s_musicFiles.page = FILES_DETAIL;
	s_musicFiles.choice = 0;
	s_musicFiles.message = 0;
	MusicFiles_Load(&s_musicFiles.detail, s_musicFiles.rows[s_musicFiles.index].source);
	MusicFiles_Preview();
}

static void MusicFiles_DrawRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	(void)context;

	if (s_musicFiles.page == FILES_LIST)
	{
		char name[NATIVE_TEXT_EDIT_MAX];
		ContentText_Fit(name, sizeof(name), s_musicFiles.rows[row].source->name,
		                FULLSCREEN_MENU_CONTENT_W - 4 * FULLSCREEN_MENU_ROW_PADDING, FONT_SMALL);
		FullScreenMenu_DrawRowLabel(name, y, ot);
		return;
	}
	static const int labels[] = {LNG_EXPANDED_CONTENT_MUSIC, LNG_EXPANDED_CONTENT_IMPORT, LNG_EXPANDED_TRACKS_NAME,
	    LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_CONTENT_MUSIC_GAIN, LNG_EXPANDED_CONTENT_MUSIC_FORMAT, LNG_EXPANDED_CONTENT_MUSIC_LOOP,
	    LNG_EXPANDED_CONTENT_MUSIC_DELETE, LNG_EXPANDED_CONTENT_CONFIRM_IMPORT};
	const struct MusicEdit *edit = MusicFiles_Edit();
	enum MusicField field = MusicFiles_Field(row);
	int label = field == FILES_SUBMIT && s_musicFiles.manage ? LNG_MEMCARD_SAVE_ACTION : labels[field];
	bool text = field == FILES_NAME || field == FILES_AUTHOR;
	bool locked = edit->duplicate && (text || field == FILES_GAIN || field == FILES_LOOP || (field == FILES_INCLUDE && s_musicFiles.catalog == &s_musicFiles.owned));
	if (field == FILES_SUBMIT && !s_musicFiles.manage && !s_musicFiles.included) { locked = true; }
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(label), !locked && field != FILES_FORMAT, y, ot);
	if (text)
	{
		ContentMenu_DrawTextValue(field == FILES_NAME ? edit->name : edit->author,
		                          selected && s_musicFiles.editing ? NativeTextEdit_Value() : NULL, y, ot);
	}
	else if (field == FILES_SONG)
	{
		ContentMenu_DrawReviewPosition(s_musicFiles.index, s_musicFiles.count, y, ot);
	}
	else if (field == FILES_INCLUDE) { ContentMenu_DrawIncluded(edit->included, y, ot); }
	else if (field == FILES_GAIN)
	{
		char value[16];
		snprintf(value, sizeof(value), "%s%d DB", edit->gainDb > 0 ? "+" : "", edit->gainDb);
		FullScreenMenu_DrawValueText(value, y, ot);
	}
	else if (field == FILES_LOOP)
	{
		FullScreenMenu_DrawValueText(LANG_GetString(edit->loop.end ? LNG_EXPANDED_TRACKS_CUSTOM : LNG_EXPANDED_CHARACTERS_COLOR_DEFAULT), y, ot);
	}
	else if (field == FILES_FORMAT)
	{
		static const char *const formats[] = {"SCA", "XA", "WAV", "MP3", "OGG"};
		FullScreenMenu_DrawValueText(formats[MusicFiles_Format()], y, ot);
	}
}

static void MusicFiles_Draw(void)
{
	struct GameTracker *g = sdata->gGT;
	u32 *ot = g->backBuffer->otMem.uiOT;
	const char *title = LANG_GetString(s_musicFiles.manage ? LNG_EXPANDED_CONTENT_MUSIC : LNG_EXPANDED_CONTENT_MUSIC_FILE);
	struct FullScreenMenu_Scroll scroll = {0};
	int message = s_musicFiles.message;
	switch (s_musicFiles.page)
	{
	case FILES_LIST:
		if (!s_musicFiles.count)
		{
			FullScreenMenu_DrawMessage(title, LANG_GetString(message ? message : LNG_EXPANDED_JB_EMPTY), g, ot);
			return;
		}
		FullScreenMenu_DrawScreen(title, 0, &s_musicFiles.scroll, s_musicFiles.count, s_musicFiles.index, MusicFiles_DrawRow, NULL, g, ot);
		return;
	case FILES_REVIEW:
	case FILES_DETAIL:
	{
		const struct MusicEdit *edit = MusicFiles_Edit();
		if (!s_musicFiles.manage) { title = LANG_GetString(LNG_EXPANDED_CONTENT_REVIEW_IMPORT); }
		if (s_musicFiles.editing) { message = LNG_EXPANDED_TRACKS_EDIT_PROMPT; }
		else if (!message && edit->duplicate) { message = LNG_EXPANDED_CONTENT_MUSIC_DUPLICATE; }
		const char *name = s_musicFiles.manage ? s_musicFiles.rows[s_musicFiles.index].source->name : edit->review->songs[0].sources->name;
		char safe[NATIVE_TEXT_EDIT_MAX];
		ContentText_Copy(safe, sizeof(safe), name);
		const char *notice = MusicFiles_Field(s_musicFiles.choice) == FILES_GAIN ? "[ - 0 DB" : safe;
		ContentMenu_DrawNotice(message ? LANG_GetString(message) : notice, ot);
		FullScreenMenu_DrawScreen(title, 0, &scroll, MusicFiles_FieldCount(), s_musicFiles.choice, MusicFiles_DrawRow, NULL, g, ot);
		return;
	}
	case FILES_LOOP_EDITOR: MusicLoop_Draw(g, ot); return;
	case FILES_DELETE:
		if (s_musicFiles.used) { FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_CONTENT_MUSIC_USED), ot); }
		FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_CONTENT_MUSIC_DELETE),
		                           LANG_GetString(LNG_EXPANDED_TRACKS_DELETE_PROMPT), g, ot);
		return;
	case FILES_CLOSED: return;
	case FILES_LOOP_WAIT: case FILES_SCAN: case FILES_PICK:
		message = LNG_LOADING;
		break;
	case FILES_COPY:
		message = LNG_EXPANDED_CONTENT_READING_FILES;
		break;
	case FILES_RELEASE:
		message = s_musicFiles.action == FILES_ACCEPT ? LNG_EXPANDED_CONTENT_INSTALLING : LNG_LOADING;
		break;
	case FILES_RESULT: break;
	}
	FullScreenMenu_DrawMessage(title, LANG_GetString(message), g, ot);
}

static bool MusicFiles_Active(void) { return s_musicFiles.page != FILES_CLOSED; }

static bool MusicFiles_Update(u32 buttons, uint64_t *selected)
{
	switch (s_musicFiles.page)
	{
	case FILES_CLOSED: return false;
	case FILES_SCAN:
		if (FullScreenMenu_Back(buttons)) { MusicFiles_Reset(); break; }
		if (!s_musicFiles.catalog)
		{
			enum MusicScanResult state = MusicLibrary_Take(&s_musicFiles.owned, NativeTrackLibrary_Current());
			if (state == MUSIC_SCANNING) { break; }
			if (state != MUSIC_READY) { MusicFiles_Result(LNG_EXPANDED_JB_FAILED); break; }
			s_musicFiles.catalog = &s_musicFiles.owned;
		}
		if (s_musicFiles.manage) { MusicFiles_Index(); }
		else if (NativeFileDialog_OpenMusic()) { s_musicFiles.page = FILES_PICK; }
		else { MusicFiles_Result(LNG_EXPANDED_ADVENTURE_DIALOG_FAILED); }
		break;
	case FILES_PICK:
	{
		enum NativeFolderDialogResult result = NativeFolderDialog_Result();
		if (result == NATIVE_FOLDER_DIALOG_SELECTED) { MusicFiles_Start(); }
		else if (result == NATIVE_FOLDER_DIALOG_CANCELLED) { MusicFiles_Reset(); }
		else if (result == NATIVE_FOLDER_DIALOG_ERROR) { MusicFiles_Result(LNG_EXPANDED_ADVENTURE_DIALOG_FAILED); }
		break;
	}
	case FILES_COPY:
	{
		const struct MusicCatalog *review = NULL;
		enum MusicJobResult result = MusicJob_PollReview(FullScreenMenu_Back(buttons), s_musicFiles.catalog, &review);
		if (result == MUSIC_WORKING) { break; }
		if (result == MUSIC_CANCELLED) { MusicFiles_Reset(); break; }
		if (result != MUSIC_REVIEW && result != MUSIC_DUPLICATE) { MusicFiles_Result(LNG_EXPANDED_JB_FAILED); break; }
		MusicFiles_Append(review, result == MUSIC_DUPLICATE);
		break;
	}
	case FILES_LOOP_WAIT:
		if (FullScreenMenu_Back(buttons)) { s_musicFiles.page = s_musicFiles.manage ? FILES_DETAIL : FILES_REVIEW; }
		else { MusicLoop_Open(); }
		break;
	case FILES_LOOP_EDITOR: MusicLoop_Input(buttons); break;
	case FILES_LIST: case FILES_DELETE: MusicFiles_Manage(buttons); break;
	case FILES_DETAIL: case FILES_REVIEW: MusicFiles_Editor(buttons); break;
	case FILES_RELEASE: MusicFiles_Finish(); break;
	case FILES_RESULT:
		if (FullScreenMenu_Back(buttons)) { MusicFiles_Reset(); }
		else if (FullScreenMenu_Confirm(buttons))
		{
			if (s_musicFiles.message == LNG_EXPANDED_JB_FAILED && s_musicFiles.catalog && !s_musicFiles.current) { MusicFiles_Next(); }
			else { MusicFiles_Reset(); }
		}
		break;
	}
	if (s_musicFiles.page == FILES_RESULT && !s_musicFiles.message)
	{
		if (selected) { *selected = s_musicFiles.selected; }
		MusicFiles_Reset();
	}
	if (!MusicFiles_Active()) { return false; }
	MusicFiles_Draw();
	return true;
}
