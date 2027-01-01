#include <common.h>
#include <platform/native_spu_memory.h>
#include <platform/native_cd.h>
#include <platform/music/music_sequence.h>
#include <stdlib.h>

// Bank zero survives level changes. The level bank is consumed when its CSEQ arrives.
static u16 *s_commonSamples, *s_songSamples;
static bool s_loadingSongBank;

enum { BANK_TRANSFER_COMPLETE = 2 };

// Bank_Load reserves a slot before any disc reads. Only a completed transfer
// can satisfy a later request for the same bank.
static bool Bank_IsLoaded(int id)
{
	for (int i = 0; i < GAME_AUDIO_BANK_COUNT; i++)
	{
		const struct Bank *bank = &GAME_AUDIO_BANKS[i];
		if (bank->bankID == id && (bank->flags & BANK_TRANSFER_COMPLETE) != 0) { return true; }
	}
	return false;
}

static void Bank_FreeSamples(u16 **samples)
{
	free(*samples);
	*samples = NULL;
}

static size_t Bank_SampleBytes(u16 slot)
{
	return (size_t)sdata->howl_spuAddrs[slot].spuSize << CTR_SPU_SAMPLE_SIZE_SHIFT;
}

static size_t Bank_BlockBytes(const u16 *block)
{
	if (block[0] >= LOAD_CD_DATA_SECTOR_SIZE / sizeof(*block)) { return 0; }
	size_t bytes = 0;
	for (int i = 1; i <= block[0]; i++)
	{
		if (block[i] >= sdata->ptrHowlHeader->numSpuAddrs) { return 0; }
		bytes += Bank_SampleBytes(block[i]);
	}
	return bytes;
}

static bool Bank_IsEffect(u16 slot)
{
	const struct HowlHeader *h = sdata->ptrHowlHeader;
	for (int i = 0; i < h->numOtherFX; i++)
	{
		if (sdata->howl_metaOtherFX[i].spuIndex == slot) { return true; }
	}
	for (int i = 0; i < h->numEngineFX; i++)
	{
		if (sdata->howl_metaEngineFX[i].spuIndex == slot) { return true; }
	}
	return false;
}

// Keep the original table for the music player. Compact only the SPU upload.
static void Bank_SplitMusic(u16 **samples, u16 *block, size_t bytes)
{
	Bank_FreeSamples(samples);
	*samples = malloc(LOAD_CD_DATA_SECTOR_SIZE + bytes);
	if (!*samples) { return; }
	memcpy(*samples, block, LOAD_CD_DATA_SECTOR_SIZE + bytes);
	u8 *src = (u8 *)block + LOAD_CD_DATA_SECTOR_SIZE;
	u8 *dst = src;
	int kept = 0;
	for (int i = 1; i <= block[0]; i++)
	{
		u16 slot = block[i];
		size_t size = Bank_SampleBytes(slot);
		if (Bank_IsEffect(slot))
		{
			block[++kept] = slot;
			memmove(dst, src, size);
			dst += size;
		}
		src += size;
	}
	block[0] = kept;
}

static void Bank_MapSamples(const u16 *block, struct MusicWave *waves)
{
	if (!block) { return; }
	const u8 *src = (const u8 *)block + LOAD_CD_DATA_SECTOR_SIZE;
	for (int i = 1; i <= block[0]; i++)
	{
		u16 slot = block[i];
		size_t size = Bank_SampleBytes(slot);
		waves[slot] = (struct MusicWave){src, size};
		src += size;
	}
}

// The header and payload are read on separate frames. Native reads finish synchronously.
static u16 s_bankHeader[LOAD_CD_DATA_SECTOR_SIZE / sizeof(u16)];
static u16 *s_bankTransfer;

static bool Bank_ReadHeader(unsigned sector, u16 *header)
{
	return NativeCD_ReadFileSectorsAt(&sdata->KartHWL_CdFile, sector, 1, header) != 0;
}

static u16 *Bank_ReadPayload(unsigned sector, const u16 *header, size_t sectors)
{
	const CdlFILE *file = &sdata->KartHWL_CdFile;
	if (!sectors || ((u64)sector + 1 + sectors) * sizeof(s_bankHeader) > (u32)file->size) { return NULL; }

	u16 *block = malloc((1 + sectors) * sizeof(s_bankHeader));
	if (!block) { return NULL; }
	memcpy(block, header, sizeof(s_bankHeader));
	if (!NativeCD_ReadFileSectorsAt(file, sector + 1, sectors, (u8 *)block + sizeof(s_bankHeader)))
	{
		Bank_FreeSamples(&block);
	}
	return block;
}

static size_t Bank_Sectors(size_t bytes)
{
	return (bytes + LOAD_CD_DATA_SECTOR_SIZE - 1) / LOAD_CD_DATA_SECTOR_SIZE;
}

static void Bank_RestoreSamples(u16 **samples, int id)
{
	Bank_FreeSamples(samples);
	if (id < 0 || id >= sdata->ptrHowlHeader->numBanks) { return; }
	u16 header[len(s_bankHeader)];
	unsigned sector = sdata->howl_bankOffsets[id];
	if (Bank_ReadHeader(sector, header))
	{
		*samples = Bank_ReadPayload(sector, header, Bank_Sectors(Bank_BlockBytes(header)));
	}
}

static void Bank_EndTransfer(void)
{
	Bank_FreeSamples(&s_bankTransfer);
	s_loadingSongBank = false;
	sdata->bankLoadStage = 4;
}

static void Bank_ReleaseBuffers(void)
{
	Bank_EndTransfer();
	Bank_FreeSamples(&s_commonSamples);
	Bank_FreeSamples(&s_songSamples);
}

static void Bank_RestoreTransfer(bool loadingSongBank)
{
	s_loadingSongBank = loadingSongBank;
	// Stages 0 and 3 need no disc data. Rehydrate only the reads already completed.
	if (sdata->bankLoadStage != 1 && sdata->bankLoadStage != 2) { return; }
	unsigned sector = sdata->bankSectorOffset;
	if (!Bank_ReadHeader(sector, s_bankHeader))
	{
		Bank_EndTransfer();
		return;
	}
	if (sdata->bankLoadStage == 2)
	{
		size_t bytes = Bank_BlockBytes(s_bankHeader);
		if (bytes == (size_t)sdata->audioAllocSize)
		{
			s_bankTransfer = Bank_ReadPayload(sector, s_bankHeader, Bank_Sectors(bytes));
		}
		if (!s_bankTransfer) { Bank_EndTransfer(); }
	}
}

void Bank_ResetAllocator()
{
	Bank_ReleaseBuffers();
	Bank_InvalidateLocalizedVoices();
	sdata->numAudioBanks = 0;
	sdata->audioAllocPtr = CTR_SPU_UNITS(0x1010);
}

int Bank_Alloc(int bankID, struct Bank *ptrBank)
{
	Bank_EndTransfer();
	if (!GAME_AUDIO_ENABLED) { return 1; }

	sdata->bankFlags = ptrBank->flags & 1;
	if (!sdata->bankFlags)
	{
		ptrBank->min = sdata->audioAllocPtr;
		ptrBank->max = 0;
	}
	sdata->ptrLastBank = ptrBank;
	sdata->bankSectorOffset = GAME_HOWL_BANK_OFFSETS[bankID & 0xffff];
	sdata->bankLoadStage = 0;
	return 1;
}

int Bank_AssignSpuAddrs()
{
	int i;
	u32 audioAllocPtr;
	int spuAddrStart;
	struct SpuAddrEntry *sae;

	// if Stage 4: Complete
	if (sdata->bankLoadStage == 4)
	{
		return 1;
	}

	if (sdata->bankLoadStage == 0)
	{
		if (!Bank_ReadHeader(sdata->bankSectorOffset, s_bankHeader))
		{
			Bank_EndTransfer();
			return 1;
		}
		sdata->bankLoadStage++;
		return 0;
	}

	if (sdata->bankLoadStage == 1)
	{
		sdata->audioAllocSize = Bank_BlockBytes(s_bankHeader);
		if (!sdata->audioAllocSize || (sdata->bankFlags && sdata->ptrLastBank->max < sdata->audioAllocSize))
		{
			Bank_EndTransfer();
			return 1;
		}

		sdata->numAudioSectors = Bank_Sectors(sdata->audioAllocSize);
		s_bankTransfer = Bank_ReadPayload(sdata->bankSectorOffset, s_bankHeader, sdata->numAudioSectors);
		if (!s_bankTransfer)
		{
			Bank_EndTransfer();
			return 1;
		}
		sdata->bankLoadStage++;
		return 0;
	}

	// Stage 2: Spu Transfer Start
	if (sdata->bankLoadStage == 2)
	{
		struct Bank *bank = sdata->ptrLastBank;
		if (!sdata->bankFlags && (bank->bankID == 0 || s_loadingSongBank))
		{
			Bank_SplitMusic(bank->bankID ? &s_songSamples : &s_commonSamples,
			                s_bankTransfer, sdata->audioAllocSize);
		}

		audioAllocPtr = bank->min;
		Smart_EnterCriticalSection();
		for (i = 0; i < s_bankTransfer[0]; i++)
		{
			sae = &sdata->howl_spuAddrs[s_bankTransfer[i + 1]];
			if (!sae->spuAddr) { sae->spuAddr = audioAllocPtr; }
			audioAllocPtr += CTR_SPU_SIZE_UNITS(sae->spuSize);
		}
		Smart_ExitCriticalSection();
		if (!sdata->bankFlags)
		{
			sdata->audioAllocSize = CTR_SPU_BYTES_AT(audioAllocPtr - bank->min);
			bank->max = audioAllocPtr - bank->min;
		}

		spuAddrStart = CTR_SPU_BYTES_AT((u32)sdata->ptrLastBank->min);

		if (sdata->audioAllocSize && spuAddrStart + sdata->audioAllocSize < CTR_SPU_CEILING)
		{
			// start transfer
			SpuSetTransferStartAddr(spuAddrStart);

			SpuWrite((u8 *)s_bankTransfer + LOAD_CD_DATA_SECTOR_SIZE, (u32)sdata->audioAllocSize);
		}

		sdata->bankLoadStage++;

		return 0;
	}

	// Stage 3: Spu Transfer End
	if (sdata->bankLoadStage == 3)
	{
		if (SpuIsTransferCompleted(SPU_TRANSFER_PEEK) == 0)
		{
			return 0;
		}

		if (sdata->bankFlags == 0)
		{
			sdata->audioAllocPtr += CTR_SPU_UNITS(sdata->audioAllocSize);
		}

		sdata->ptrLastBank->flags |= BANK_TRANSFER_COMPLETE;

		Bank_EndTransfer();
		return 1;
	}

	return 0;
}

void Bank_Destroy(struct Bank *ptrLastBank)
{
	int flags;

	if (GAME_AUDIO_ENABLED == 0)
	{
		return;
	}

	flags = ptrLastBank->flags & 1;
	if (ptrLastBank->bankID == 0) { Bank_FreeSamples(&s_commonSamples); }

	Bank_ClearInRange(ptrLastBank->min, ptrLastBank->max);

	if (flags == 0)
	{
		// NOTE(aalhendi): Only the last bank can release the allocation tail.
		sdata->audioAllocPtr = ptrLastBank->min;
	}

	ptrLastBank->flags &= ~BANK_TRANSFER_COMPLETE;
}

void Bank_ClearInRange(u16 min, u16 max)
{
	Bank_ClearLocalizedVoices(min, max);
	u32 i;
	u32 count;
	struct HowlHeader *header;
	struct HowlHeader *loopHeader;
	struct SpuAddrEntry *sae;
	u32 lower;
	register u32 upper CTR_PSX_REGISTER("$4");
	register u32 sum CTR_PSX_REGISTER("$5");

	header = GAME_HOWL_HEADER;
	// NOTE(aalhendi): Retail loads the header before adding these bounds in order.
	CTR_PSX_ADD_U32(sum, min, max);
	CTR_PSX_DEPEND_VALUE(sum, header);
	if (header->numSpuAddrs == 0)
	{
		return;
	}
	i = 0;
	lower = (u16)min;
	upper = (u16)sum;
	loopHeader = header;
	sae = GAME_HOWL_SPU_ADDRS;
	Smart_EnterCriticalSection();
	do
	{
		if (sae->spuAddr >= lower && sae->spuAddr < upper)
		{
			sae->spuAddr = 0;
		}
		count = (u32)loopHeader->numSpuAddrs;
		// NOTE(aalhendi): Reload the count before advancing the loop index.
		CTR_PSX_OBSERVE_VALUE(count);
		i++;
		sae++;
	} while (i < count);
	Smart_ExitCriticalSection();
}

int Bank_Load(int bankID, struct Bank *ptrBank)
{
	// NOTE(aalhendi): These register lifetimes preserve retail's argument copy and bank-array base.
	register int bankForAlloc CTR_PSX_REGISTER("$6");
	register struct Bank *bankBase CTR_PSX_REGISTER("$3");
	u32 countCheck;
	u32 numBanks;

	// NOTE(aalhendi): The pointer dependency leaves the first count load's
	// delay slot available for the a0-to-a2 copy.
	GAME_AUDIO_BANK_COUNT_LOAD_AFTER(countCheck, ptrBank);
	CTR_PSX_COPY_VALUE(bankForAlloc, bankID);

	if (countCheck >= 8)
	{
		return 0;
	}
	// NOTE(aalhendi): Retail rereads the count after checking capacity.
	CTR_PSX_RELOAD(sdata->numAudioBanks);
	numBanks = GAME_AUDIO_BANK_COUNT;
	bankBase = GAME_AUDIO_BANKS;
	bankBase[numBanks].bankID = bankID & 0xffff;
	if ((bankBase[numBanks].flags & 3) != 0)
	{
		return 0;
	}
	if (Bank_Alloc((u16)bankForAlloc, &bankBase[numBanks]) == 0)
	{
		return 0;
	}
	// NOTE(aalhendi): Retail returns the bank index in the first byte only.
	*(u8 *)ptrBank = GAME_AUDIO_BANK_COUNT++;
	return 1;
}

int Bank_DestroyLast()
{
	u8 count = GAME_AUDIO_BANK_COUNT;

	if (count != 0)
	{
		count--;
		GAME_AUDIO_BANK_COUNT = count;
		Bank_Destroy(&GAME_AUDIO_BANKS[count]);
		return 1;
	}
	return 0;
}

void Bank_DestroyUntilIndex(int index)
{
	struct Bank *ptrLastBank;
	u16 bankID = index;
	u32 slot;

	while (GAME_AUDIO_BANK_COUNT != 0)
	{
		slot = GAME_AUDIO_BANK_COUNT;
		slot--;
		// NOTE(aalhendi): Keep the decrement before the shift instead of folding it into the array base.
		CTR_PSX_OBSERVE_VALUE(slot);
		ptrLastBank = &GAME_AUDIO_BANKS[slot];

		if ((u16)ptrLastBank->bankID == bankID)
		{
			return;
		}

		Bank_DestroyLast();
	}
}

void Bank_DestroyAll()
{
	u8 count = GAME_AUDIO_BANK_COUNT;

	if (count == 0)
	{
		return;
	}
	do
	{
		Bank_DestroyLast();
		count = GAME_AUDIO_BANK_COUNT;
	} while (count != 0);
}
