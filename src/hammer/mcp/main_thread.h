#pragma once
// Marshals work onto Hammer's UI thread (the thread running CHammer::MainLoop).
//
// Jobs are delivered through a message-only window, so they run from Hammer's own
// PeekMessage/DispatchMessage pump - including the nested pumps of modal dialogs.
// Structured exceptions raised inside a job (access violations in Hammer code) are
// translated into mainthread::SehError and rethrown to the caller.
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace mainthread
{
struct SehError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

struct Timeout : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

// Must be called on the UI thread before Hammer's main loop starts.
void init();
bool is_main();

// Runs fn on the UI thread and blocks until it finishes (or timeout_ms elapses -> Timeout).
// Exceptions thrown by fn are rethrown here. Calling from the UI thread runs fn inline.
void run(const std::function<void()> &fn, unsigned timeout_ms);

template <class F> auto call(F &&fn, unsigned timeout_ms = 120000) -> std::invoke_result_t<F>
{
	using R = std::invoke_result_t<F>;
	if constexpr (std::is_void_v<R>)
	{
		run([&] { fn(); }, timeout_ms);
	}
	else
	{
		std::optional<R> out;
		run([&] { out.emplace(fn()); }, timeout_ms);
		return std::move(*out);
	}
}

// Fire-and-forget.
void post(std::function<void()> fn);

// Pumps pending messages on the UI thread for up to `ms` milliseconds (lets Hammer repaint,
// process posted notifications, run idle handlers). Only valid on the UI thread.
void pump(unsigned ms);

// Shutdown-only: runs queued dispatcher jobs without invoking Hammer's frame/idle handlers.
void drain_pending();
} // namespace mainthread
