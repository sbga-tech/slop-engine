"""Minimal MCP stdio client for driving hammer_mcp.exe in tests and smoke runs.

Library:
    from hammer_mcp_client import HammerMcp
    with HammerMcp(headless=True) as h:
        print(h.call("hammer_status"))

CLI (runs the calls in order inside one Hammer session):
    python hammer_mcp_client.py [--headless] [--exe PATH] [--images DIR] [--log FILE] \
        call hammer_status {} call map_new {} ...
    python hammer_mcp_client.py --headless --list        # print tool names
"""
import argparse
import base64
import ctypes
from ctypes import wintypes
import json
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_EXE = os.path.join(HERE, "..", "..", "..", "..", "game", "bin", "x64", "hammer_mcp.exe")


class McpError(RuntimeError):
    pass


def on_hammer_desktop(pid, action):
    """Runs action(top-level windows of the Hammer process) and returns its result.

    Headless windows are on a hidden desktop, and most window functions only work from a thread on the same one.
    """
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    on_window = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    on_desktop = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.LPWSTR, wintypes.LPARAM)
    user32.GetProcessWindowStation.restype = wintypes.HANDLE
    user32.EnumDesktopsW.argtypes = [wintypes.HANDLE, on_desktop, wintypes.LPARAM]
    user32.OpenDesktopW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    user32.OpenDesktopW.restype = wintypes.HANDLE
    user32.SetThreadDesktop.argtypes = [wintypes.HANDLE]
    user32.CloseDesktop.argtypes = [wintypes.HANDLE]
    user32.EnumWindows.argtypes = [on_window, wintypes.LPARAM]
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    names, windows, outcome = [], [], []

    @on_desktop
    def desktop(name, _):
        names.append(name)
        return True

    @on_window
    def window(hwnd, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid:
            windows.append(hwnd)
        return True

    def visit(handle):
        if user32.SetThreadDesktop(handle):
            user32.EnumWindows(window, 0)
            if windows:
                outcome.append(action(windows))

    user32.EnumDesktopsW(user32.GetProcessWindowStation(), desktop, 0)
    for name in names:
        handle = user32.OpenDesktopW(name, 0, False, 0x00C1)  # READOBJECTS | ENUMERATE | WRITEOBJECTS
        if handle:
            thread = threading.Thread(target=visit, args=(handle,))
            thread.start()
            thread.join()
            user32.CloseDesktop(handle)
        if outcome:
            return outcome[0]
    return action([])


class HammerMcp:
    def __init__(self, exe=None, headless=True, extra_args=None, log_file=None, stderr=None, timeout=600):
        exe = os.path.abspath(exe or os.environ.get("HAMMER_MCP_EXE", DEFAULT_EXE))
        args = [exe]
        if headless:
            args.append("--headless")
        if log_file:
            args += ["--log", log_file]
        args += list(extra_args or [])
        self.timeout = timeout
        self.proc = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=stderr if stderr is not None else sys.stderr)
        self._id = 0
        self._lock = threading.Lock()
        self._responses = {}
        self._cv = threading.Condition()
        self._reader = threading.Thread(target=self._read_loop, daemon=True)
        self._reader.start()
        init = self.request("initialize", {
            "protocolVersion": "2025-06-18",
            "capabilities": {},
            "clientInfo": {"name": "hammer_mcp_tests", "version": "1"},
        })
        self.server_info = init
        self.notify("notifications/initialized", {})

    # -- transport -------------------------------------------------------------------------
    def _read_loop(self):
        for raw in self.proc.stdout:
            line = raw.decode("utf-8", "replace").strip()
            if not line:
                continue
            try:
                msg = json.loads(line)
            except json.JSONDecodeError:
                print("[client] non-JSON line on stdout: %r" % line[:200], file=sys.stderr)
                continue
            if "id" in msg and msg.get("id") is not None:
                with self._cv:
                    self._responses[msg["id"]] = msg
                    self._cv.notify_all()
        with self._cv:
            self._responses["__eof__"] = True
            self._cv.notify_all()

    def _send(self, obj):
        data = (json.dumps(obj) + "\n").encode("utf-8")
        self.proc.stdin.write(data)
        self.proc.stdin.flush()

    def notify(self, method, params=None):
        self._send({"jsonrpc": "2.0", "method": method, "params": params or {}})

    def request(self, method, params=None, timeout=None):
        with self._lock:
            self._id += 1
            rid = self._id
        self._send({"jsonrpc": "2.0", "id": rid, "method": method, "params": params or {}})
        deadline = time.time() + (timeout or self.timeout)
        with self._cv:
            while rid not in self._responses:
                if "__eof__" in self._responses:
                    raise McpError("server exited (code %s)" % self.proc.poll())
                left = deadline - time.time()
                if left <= 0:
                    raise McpError("timeout waiting for %s" % method)
                self._cv.wait(left)
            msg = self._responses.pop(rid)
        if "error" in msg:
            raise McpError("%s: %s" % (method, msg["error"]))
        return msg["result"]

    # -- helpers ---------------------------------------------------------------------------
    def tools(self):
        return self.request("tools/list")["tools"]

    def call_raw(self, name, arguments=None, timeout=None):
        return self.request("tools/call", {"name": name, "arguments": arguments or {}}, timeout=timeout)

    def call(self, name, arguments=None, timeout=None, check=True):
        """Returns (texts, images, is_error); images are (mime, bytes). Raises on isError when check."""
        res = self.call_raw(name, arguments, timeout)
        texts, images = [], []
        for c in res.get("content", []):
            if c.get("type") == "text":
                texts.append(c["text"])
            elif c.get("type") == "image":
                images.append((c.get("mimeType"), base64.b64decode(c["data"])))
        if check and res.get("isError"):
            raise McpError("%s failed: %s" % (name, "\n".join(texts)))
        return texts, images, bool(res.get("isError"))

    def call_json(self, name, arguments=None, timeout=None):
        """Calls a tool whose first text block is JSON and returns it parsed."""
        texts, _, _ = self.call(name, arguments, timeout)
        return json.loads(texts[0])

    def hammer_pid(self):
        return self.call_json("hammer_status")["instance"]["pid"]

    def close(self, timeout=60):
        try:
            self.proc.stdin.close()
        except OSError:
            pass
        try:
            self.proc.wait(timeout)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe")
    ap.add_argument("--headless", action="store_true")
    ap.add_argument("--images", help="directory for returned images")
    ap.add_argument("--log")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--keep-open", action="store_true", help="wait for Enter before closing Hammer")
    ap.add_argument("rest", nargs=argparse.REMAINDER)
    a = ap.parse_args()

    calls = []
    rest = a.rest
    i = 0
    while i < len(rest):
        if rest[i] != "call" or i + 1 >= len(rest):
            ap.error("expected: call <tool> [json-args]")
        name = rest[i + 1]
        args = {}
        i += 2
        if i < len(rest) and rest[i] != "call":
            args = json.loads(rest[i])
            i += 1
        calls.append((name, args))

    with HammerMcp(exe=a.exe, headless=a.headless, log_file=a.log) as h:
        if a.list:
            for t in h.tools():
                print(t["name"], "-", t["description"].split("\n")[0])
        for n, (name, args) in enumerate(calls):
            t0 = time.time()
            texts, images, err = h.call(name, args, check=False)
            print("=== %s %s (%.2fs)%s" % (name, json.dumps(args), time.time() - t0, " ERROR" if err else ""))
            for t in texts:
                print(t)
            for k, (mime, data) in enumerate(images):
                if a.images:
                    os.makedirs(a.images, exist_ok=True)
                    ext = "png" if mime == "image/png" else "jpg"
                    path = os.path.join(a.images, "%02d_%s_%d.%s" % (n, name, k, ext))
                    with open(path, "wb") as f:
                        f.write(data)
                    print("[image] %s (%d bytes)" % (path, len(data)))
                else:
                    print("[image] %s %d bytes" % (mime, len(data)))
        if a.keep_open:
            input("Press Enter to close Hammer...")


if __name__ == "__main__":
    main()
