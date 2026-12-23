#include "mcp/prelude.h"

#include <algorithm>
#include <deque>
#include <format>

#include "resource.h"
#include "progdlg.h"

#include "mcp/core.h"
#include "mcp/automation.h"
#include "mcp/game_config.h"
#include "mcp/host.h"
#include "mcp/log.h"
#include "mcp/main_thread.h"

namespace automation
{
namespace
{
constexpr UINT kWatchIntervalMs = 15;
constexpr ULONGLONG kRetryMs = 500;

// UI thread only.
Scope *g_current = nullptr;
std::deque<std::string> g_recent;
UINT_PTR g_timer = 0;
bool g_headless = false;
std::vector<HWND> g_existing; // dialogs already open when the outermost tool call started
HWND g_dismissed = nullptr;
ULONGLONG g_dismissedAt = 0;

std::vector<int> buttons_for(unsigned type)
{
	switch (type & MB_TYPEMASK)
	{
	case MB_OKCANCEL: return {IDOK, IDCANCEL};
	case MB_ABORTRETRYIGNORE: return {IDABORT, IDRETRY, IDIGNORE};
	case MB_YESNOCANCEL: return {IDYES, IDNO, IDCANCEL};
	case MB_YESNO: return {IDYES, IDNO};
	case MB_RETRYCANCEL: return {IDRETRY, IDCANCEL};
	case MB_CANCELTRYCONTINUE: return {IDCANCEL, IDTRYAGAIN, IDCONTINUE};
	default: return {IDOK};
	}
}

int choose(const std::vector<int> &buttons, int default_button)
{
	auto has = [&](int id) { return std::find(buttons.begin(), buttons.end(), id) != buttons.end(); };
	if (g_current)
	{
		const int forced = g_current->message_box_answer();
		return forced && has(forced) ? forced : default_button;
	}
	for (int id : {IDNO, IDCANCEL, IDOK})
		if (has(id)) return id;
	return default_button;
}

void report(std::string message)
{
	hlog::info("{}", message);
	if (g_current) g_current->add_message(std::move(message));
}

std::string window_text(HWND window)
{
	std::string text(GetWindowTextLengthA(window) + 1, '\0');
	text.resize(GetWindowTextA(window, text.data(), static_cast<int>(text.size())));
	return hm::to_utf8(text.c_str());
}

std::vector<HWND> open_dialogs()
{
	std::vector<HWND> dialogs;
	EnumThreadWindows(GetCurrentThreadId(), [](HWND window, LPARAM out) -> BOOL {
		char name[16];
		if (IsWindowVisible(window) && GetClassNameA(window, name, sizeof(name)) && strcmp(name, "#32770") == 0)
			reinterpret_cast<std::vector<HWND> *>(out)->push_back(window);
		return TRUE;
	}, reinterpret_cast<LPARAM>(&dialogs));
	return dialogs;
}

// The text control of a system message box, or nullptr for any other dialog.
HWND message_box_text(HWND dialog)
{
	if (CWnd::FromHandlePermanent(dialog))
		return nullptr;
	for (HWND child = GetWindow(dialog, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
	{
		char name[16];
		if (!GetClassNameA(child, name, sizeof(name)) || (_stricmp(name, "Static") != 0 && _stricmp(name, "Button") != 0))
			return nullptr;
	}
	return GetDlgItem(dialog, 0xFFFF);
}

// Runs from the message loop of whatever modal dialog is open: a tool call only gets here through one,
// because Hammer's own loop is waiting for the call to return.
void CALLBACK watch(HWND, UINT, UINT_PTR, DWORD)
{
	if (hm::gameconfig::pending()) return;
	for (HWND dialog : open_dialogs())
	{
		HWND owner = GetWindow(dialog, GW_OWNER);
		if (!IsWindowEnabled(dialog) || (owner && IsWindowEnabled(owner)) ||
		    std::find(g_existing.begin(), g_existing.end(), dialog) != g_existing.end())
			continue; // under another modal dialog, modeless, or the user's own
		if (dynamic_cast<CProgressDlg *>(CWnd::FromHandlePermanent(dialog)))
			continue; // disables its owner like a modal dialog, but the operation goes on
		const bool retry = dialog == g_dismissed;
		if (retry && GetTickCount64() - g_dismissedAt < kRetryMs) return;
		g_dismissed = dialog;
		g_dismissedAt = GetTickCount64();

		int answer = IDCANCEL;
		std::string message;
		if (HWND text = message_box_text(dialog))
		{
			std::vector<int> buttons;
			for (int id = IDOK; id <= IDCONTINUE; ++id)
				if (GetDlgItem(dialog, id)) buttons.push_back(id);
			answer = choose(buttons, LOWORD(SendMessageA(dialog, DM_GETDEFID, 0, 0)));
			message = std::format("[message box] {}: {} -> answered {}", window_text(dialog), window_text(text), answer);
		}
		else
			message = std::format("[dialog] suppressed modal dialog \"{}\" (cancelled)", window_text(dialog));
		if (!retry) report(std::move(message));
		PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(answer, BN_CLICKED), reinterpret_cast<LPARAM>(GetDlgItem(dialog, answer)));
		return;
	}
}

void update_timer()
{
	const bool wanted = g_current || g_headless;
	if (wanted && !g_timer) g_timer = SetTimer(nullptr, 0, kWatchIntervalMs, watch);
	if (!wanted && g_timer)
	{
		KillTimer(nullptr, g_timer);
		g_timer = 0;
	}
}
} // namespace

Scope::Scope() : m_outer(g_current)
{
	if (!m_outer) g_existing = open_dialogs();
	g_current = this;
	update_timer();
}

Scope::~Scope()
{
	g_current = m_outer;
	if (m_outer)
	{
		for (auto &m : m_messages)
			m_outer->m_messages.push_back(std::move(m));
		return;
	}
	g_existing.clear();
	update_timer();
}

Scope *Scope::current() { return mainthread::is_main() ? g_current : nullptr; }

int Scope::message_box_answer() const
{
	return m_forcedAnswer || !m_outer ? m_forcedAnswer : m_outer->message_box_answer();
}

void Scope::add_message(std::string msg)
{
	if (g_recent.size() == 2048)
		g_recent.pop_front();
	g_recent.push_back(msg);
	m_messages.push_back(std::move(msg));
}

void watch_headless()
{
	g_headless = true;
	update_timer();
}

int answer_message_box(const char *text, unsigned type)
{
	if (!Scope::current() && !(g_headless && mainthread::is_main())) return 0;
	const auto buttons = buttons_for(type);
	const size_t index = (type & MB_DEFMASK) >> 8;
	const int answer = choose(buttons, buttons[index < buttons.size() ? index : 0]);
	report(std::format("[message box] {} -> answered {}", hm::to_utf8(text), answer));
	return answer;
}

void on_hammer_message(const char *kind, const char *text)
{
	if (auto *scope = Scope::current())
		scope->add_message(std::format("[hammer {}] {}", kind, hm::to_utf8(text)));
	hlog::debug("hammer {}: {}", kind, text);
}

std::vector<std::string> recent_messages(size_t limit, bool clear)
{
	const auto count = std::min(limit, g_recent.size());
	std::vector<std::string> result(g_recent.end() - count, g_recent.end());
	if (clear)
		g_recent.clear();
	return result;
}
} // namespace automation
