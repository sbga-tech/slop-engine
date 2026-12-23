#include "mcp/prelude.h"

#include "mcp/log.h"

#include <mutex>

namespace hlog
{
static HANDLE g_file = nullptr;
static std::mutex g_mutex;

void init(const wchar_t *logFile)
{
	if (logFile && *logFile)
	{
		g_file = CreateFileW(logFile, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (g_file == INVALID_HANDLE_VALUE)
			g_file = nullptr;
	}
}

void write(Level level, std::string_view msg)
{
	if (!g_file) return;
	static const char *names[] = {"debug", "info", "warn", "error"};
	SYSTEMTIME st;
	GetLocalTime(&st);
	std::string line = std::format("[{:02}:{:02}:{:02}.{:03}] [{}] {}\n", st.wHour, st.wMinute, st.wSecond,
	                               st.wMilliseconds, names[(int)level], msg);
	std::lock_guard lock(g_mutex);
	DWORD written;
	WriteFile(g_file, line.data(), (DWORD)line.size(), &written, nullptr);
}
} // namespace hlog
