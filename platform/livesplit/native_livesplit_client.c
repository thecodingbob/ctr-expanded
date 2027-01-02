#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include <platform/livesplit/native_livesplit_client.h>

#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#if defined(_WIN32)
typedef SOCKET LiveSplitSocket;
#define LIVESPLIT_NO_SOCKET INVALID_SOCKET
#else
typedef int LiveSplitSocket;
#define LIVESPLIT_NO_SOCKET (-1)
#endif

#if defined(MSG_NOSIGNAL)
#define LIVESPLIT_SEND_FLAGS MSG_NOSIGNAL
#else
#define LIVESPLIT_SEND_FLAGS 0
#endif

enum
{
	LIVESPLIT_RETRY_MS = 2000,
	LIVESPLIT_CONNECT_TIMEOUT_MS = 5000,
	LIVESPLIT_CHECK_INTERVAL_MS = 250,
	LIVESPLIT_LINE_SIZE = 64,
};

static LiveSplitSocket s_socket = LIVESPLIT_NO_SOCKET;
static bool s_connected;
static uint64_t s_nextAttemptMS;
static uint64_t s_deadlineMS;
static uint64_t s_updateMS;

static void LiveSplit_CloseSocket(LiveSplitSocket handle)
{
#if defined(_WIN32)
	closesocket(handle);
#else
	close(handle);
#endif
}

static bool LiveSplit_WouldBlock(void)
{
#if defined(_WIN32)
	return WSAGetLastError() == WSAEWOULDBLOCK;
#else
	return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
#endif
}

static bool LiveSplit_SetNonBlocking(LiveSplitSocket handle)
{
#if defined(_WIN32)
	u_long enabled = 1;
	return ioctlsocket(handle, FIONBIO, &enabled) == 0;
#else
	const int flags = fcntl(handle, F_GETFL, 0);
	return flags >= 0 && handle < FD_SETSIZE && fcntl(handle, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

static bool LiveSplit_StartSockets(void)
{
#if defined(_WIN32)
	static bool started;
	WSADATA data;
	if (!started)
	{
		started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
	}
	return started;
#else
	return true;
#endif
}

void NativeLiveSplitClient_Close(void)
{
	if (s_socket != LIVESPLIT_NO_SOCKET)
	{
		LiveSplit_CloseSocket(s_socket);
	}
	s_socket = LIVESPLIT_NO_SOCKET;
	s_connected = false;
	s_nextAttemptMS = 0;
}

static void LiveSplit_RetryLater(uint64_t nowMS)
{
	NativeLiveSplitClient_Close();
	s_nextAttemptMS = nowMS + LIVESPLIT_RETRY_MS;
}

static void LiveSplit_BeginConnect(uint16_t port, uint64_t nowMS)
{
	if (nowMS < s_nextAttemptMS)
	{
		return;
	}
	if (LiveSplit_StartSockets())
	{
		s_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	}
	if (s_socket == LIVESPLIT_NO_SOCKET || !LiveSplit_SetNonBlocking(s_socket))
	{
		LiveSplit_RetryLater(nowMS);
		return;
	}

	// Splits are single short lines, which must not wait to be combined.
	const int noDelay = 1;
	setsockopt(s_socket, IPPROTO_TCP, TCP_NODELAY, (const char *)&noDelay, sizeof(noDelay));

	union
	{
		struct sockaddr_in in;
		struct sockaddr any;
	} address;
	memset(&address, 0, sizeof(address));
	address.in.sin_family = AF_INET;
	address.in.sin_port = htons(port);
	address.in.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	s_deadlineMS = nowMS + LIVESPLIT_CONNECT_TIMEOUT_MS;
	if (connect(s_socket, &address.any, sizeof(address.in)) != 0 && !LiveSplit_WouldBlock())
	{
		LiveSplit_RetryLater(nowMS);
	}
}

static void LiveSplit_FinishConnect(uint64_t nowMS)
{
	fd_set writable;
	fd_set failed;
	struct timeval noWait = {0, 0};
	FD_ZERO(&writable);
	FD_ZERO(&failed);
	FD_SET(s_socket, &writable);
	FD_SET(s_socket, &failed);
	const int ready = select((int)s_socket + 1, NULL, &writable, &failed, &noWait);
	if (ready == 0 && nowMS < s_deadlineMS)
	{
		return;
	}

	int error = 0;
#if defined(_WIN32)
	int length = sizeof(error);
#else
	socklen_t length = sizeof(error);
#endif
	if (ready <= 0 || !FD_ISSET(s_socket, &writable) || getsockopt(s_socket, SOL_SOCKET, SO_ERROR, (char *)&error, &length) != 0 || error != 0)
	{
		LiveSplit_RetryLater(nowMS);
		return;
	}
	s_connected = true;
	s_deadlineMS = nowMS + LIVESPLIT_CHECK_INTERVAL_MS;
}

// LiveSplit answers none of the commands sent here, so data only needs dropping.
static void LiveSplit_CheckOpen(uint64_t nowMS)
{
	char ignored[LIVESPLIT_LINE_SIZE];
	const int received = (int)recv(s_socket, ignored, sizeof(ignored), 0);
	if (received == 0 || (received < 0 && !LiveSplit_WouldBlock()))
	{
		LiveSplit_RetryLater(nowMS);
	}
}

void NativeLiveSplitClient_Update(uint16_t port, uint64_t nowMS)
{
	s_updateMS = nowMS;
	if (s_socket == LIVESPLIT_NO_SOCKET)
	{
		LiveSplit_BeginConnect(port, nowMS);
	}
	else if (!s_connected)
	{
		LiveSplit_FinishConnect(nowMS);
	}
	else if (nowMS >= s_deadlineMS)
	{
		s_deadlineMS = nowMS + LIVESPLIT_CHECK_INTERVAL_MS;
		LiveSplit_CheckOpen(nowMS);
	}
}

bool NativeLiveSplitClient_IsConnected(void)
{
	return s_connected;
}

void NativeLiveSplitClient_Send(const char *command)
{
	if (!s_connected)
	{
		return;
	}
	char line[LIVESPLIT_LINE_SIZE];
	const int length = snprintf(line, sizeof(line), "%s\n", command);
	if (length < 0 || (size_t)length >= sizeof(line))
	{
		return;
	}
	// A full buffer means LiveSplit stopped reading. Reconnecting beats half a line.
	if ((int)send(s_socket, line, (size_t)length, LIVESPLIT_SEND_FLAGS) != length)
	{
		LiveSplit_RetryLater(s_updateMS);
	}
}
