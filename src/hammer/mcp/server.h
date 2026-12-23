#pragma once
// MCP newline-delimited JSON-RPC 2.0 over a named pipe. hammer_mcp.exe connects it to a client's stdio.
#include <string>

namespace mcp
{
// The byte-mode pipe already exists when this returns; each connection has independent MCP state.
void start_server();
// Stops accepting, cancels/closes all streams, then joins the serialized worker.
// Call on the UI thread before Hammer teardown; only pending dispatcher jobs are drained.
void stop_server();
// Connected clients; safe to read on any thread.
unsigned shared_sessions();
// Whether the current tool call came from a client other than the one that started Hammer.
bool attached_session();
std::wstring pipe_name();
// Broadcasts a JSON-RPC notification (e.g. notifications/message); thread-safe.
void notify(const char *method, const char *paramsJson);
} // namespace mcp
