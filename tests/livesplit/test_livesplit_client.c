#include <shared/ctr_test.h>

// Included whole for the socket names, so the server side needs no second set.
#include <platform/livesplit/native_livesplit_client.c>
#include <SDL3/SDL_timer.h>
#include <stdlib.h>

// EXIT_SKIPPED matches SKIP_RETURN_CODE in tests/CMakeLists.txt.
enum { WAIT_STEPS = 500, BUFFER_SIZE = 256, EXIT_SKIPPED = 77 };

static LiveSplitSocket listener;
static uint16_t port;
static uint64_t now;

static void Listen(void)
{
	union
	{
		struct sockaddr_in in;
		struct sockaddr any;
	} address;
	memset(&address, 0, sizeof(address));
	address.in.sin_family = AF_INET;
	address.in.sin_port = htons(port);
	address.in.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
#if defined(_WIN32)
	int length = sizeof(address);
#else
	socklen_t length = sizeof(address);
#endif
	const int reuse = 1;
	listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#if !defined(_WIN32)
	// Docker 29.4.2 refuses sockets to 32-bit programs.
	if (listener == LIVESPLIT_NO_SOCKET && errno == ENOSYS)
	{
		printf("skipped: no sockets here\n");
		exit(EXIT_SKIPPED);
	}
#endif
	setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));
	if (bind(listener, &address.any, sizeof(address.in)) != 0 || listen(listener, 1) != 0 ||
	    getsockname(listener, &address.any, &length) != 0)
	{
		CtrTest_Bail("cannot open a local server");
	}
	port = ntohs(address.in.sin_port);
}

static bool WaitFor(bool wanted)
{
	for (int i = 0; i < WAIT_STEPS && NativeLiveSplitClient_IsConnected() != wanted; i++)
	{
		NativeLiveSplitClient_Update(port, now);
		SDL_Delay(1);
		now++;
	}
	return NativeLiveSplitClient_IsConnected() == wanted;
}

static bool Receives(LiveSplitSocket peer, const char *expected)
{
	char text[BUFFER_SIZE] = {0};
	size_t length = 0;
	while (length < strlen(expected))
	{
		const int received = (int)recv(peer, text + length, (int)(sizeof(text) - 1 - length), 0);
		if (received <= 0)
		{
			break;
		}
		length += (size_t)received;
	}
	return strcmp(text, expected) == 0;
}

int main(void)
{
	if (!LiveSplit_StartSockets())
	{
		CtrTest_Bail("no sockets");
	}

	CTR_TEST_SECTION("connect and send");
	Listen();
	CTR_TEST_CHECK(WaitFor(true), "connects to a running server");
	LiveSplitSocket peer = accept(listener, NULL, NULL);
	NativeLiveSplitClient_Send("starttimer");
	NativeLiveSplitClient_Send("setgametime 0:00:01.500");
	CTR_TEST_CHECK(Receives(peer, "starttimer\nsetgametime 0:00:01.500\n"), "commands arrive as lines");

	CTR_TEST_SECTION("server leaves and returns");
	LiveSplit_CloseSocket(peer);
	LiveSplit_CloseSocket(listener);
	NativeLiveSplitClient_Update(port, now);
	CTR_TEST_CHECK(NativeLiveSplitClient_IsConnected(), "the next frame does not poll the peer again");
	now += LIVESPLIT_CHECK_INTERVAL_MS;
	CTR_TEST_CHECK(WaitFor(false), "notices that LiveSplit closed");
	Listen();
	now += LIVESPLIT_RETRY_MS;
	CTR_TEST_CHECK(WaitFor(true), "connects again");
	peer = accept(listener, NULL, NULL);

	CTR_TEST_SECTION("a stuck LiveSplit");
	int sends = 0;
	while (NativeLiveSplitClient_IsConnected() && sends < 10000000)
	{
		NativeLiveSplitClient_Send("setgametime 0:00:01.500");
		sends++;
	}
	CTR_TEST_CHECK(!NativeLiveSplitClient_IsConnected(), "drops a server that stops reading");
	NativeLiveSplitClient_Update(port, now);
	CTR_TEST_CHECK(s_socket == LIVESPLIT_NO_SOCKET, "waits before trying again");
	LiveSplit_CloseSocket(peer);
	LiveSplit_CloseSocket(listener);

	CTR_TEST_SECTION("no LiveSplit");
	now += LIVESPLIT_RETRY_MS;
	const Uint64 start = SDL_GetTicks();
	for (int i = 0; i < WAIT_STEPS; i++)
	{
		now += LIVESPLIT_RETRY_MS;
		NativeLiveSplitClient_Update(port, now);
	}
	CTR_TEST_CHECK(SDL_GetTicks() - start < 1000, "looking for it does not hold up the game");
	NativeLiveSplitClient_Close();
	return CtrTest_Summary();
}
