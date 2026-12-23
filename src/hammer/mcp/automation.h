#pragma once
// Automation scope: while a tool call runs on the UI thread, message boxes, modal dialogs and
// message-window lines are captured instead of waiting for a user.
//
// Message boxes get their default button unless set_message_box_answer() overrides it; other modal
// dialogs are cancelled. Everything captured is appended to the tool result as "Hammer messages".
#include <string>
#include <vector>

namespace automation
{
class Scope
{
public:
	Scope();
	~Scope();
	Scope(const Scope &) = delete;
	Scope &operator=(const Scope &) = delete;

	// Innermost active scope on the UI thread, or nullptr outside tool calls.
	static Scope *current();

	// Force the answer for every message box (IDYES, IDNO, IDOK, IDCANCEL, ...). 0 = default button.
	void set_message_box_answer(int id) { m_forcedAnswer = id; }
	int message_box_answer() const;

	void add_message(std::string msg);
	const std::vector<std::string> &messages() const { return m_messages; }
	void clear_messages() { m_messages.clear(); }

private:
	Scope *m_outer;
	std::vector<std::string> m_messages;
	int m_forcedAnswer = 0;
};

// In headless mode nobody can answer a dialog raised outside a tool call either; those get the most
// conservative answer (No / Cancel / OK). Call once on the UI thread.
void watch_headless();

// For CHammer::DoMessageBox: the button to answer with, or 0 when the box should be shown. Text is ANSI.
int answer_message_box(const char *text, unsigned type);
// For CMessageWnd::AddMsg.
void on_hammer_message(const char *kind, const char *text);

// Bounded session history of captured tool messages, UI thread only.
std::vector<std::string> recent_messages(size_t limit, bool clear = false);
} // namespace automation
