#pragma once
// Server log, written to the file given with -mcp_log; without one, messages are dropped.
#include <format>
#include <string>
#include <string_view>

namespace hlog
{
enum class Level
{
	Debug,
	Info,
	Warn,
	Error
};

void init(const wchar_t *logFile);
void write(Level level, std::string_view msg);

template <class... A> void debug(std::format_string<A...> f, A &&...a) { write(Level::Debug, std::format(f, std::forward<A>(a)...)); }
template <class... A> void info(std::format_string<A...> f, A &&...a) { write(Level::Info, std::format(f, std::forward<A>(a)...)); }
template <class... A> void warn(std::format_string<A...> f, A &&...a) { write(Level::Warn, std::format(f, std::forward<A>(a)...)); }
template <class... A> void error(std::format_string<A...> f, A &&...a) { write(Level::Error, std::format(f, std::forward<A>(a)...)); }
} // namespace hlog
