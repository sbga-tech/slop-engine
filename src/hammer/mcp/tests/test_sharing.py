"""Real headless Hammer sharing, registry and session-lifetime regressions.

Run: python test_sharing.py --exe <game>/bin/x64/hammer_mcp.exe
Each child gets a private LOCALAPPDATA, preserving the user's instance registry.
All client EOFs are sent before cleanup may kill any timed-out child process.
"""
import argparse
import contextlib
from concurrent.futures import ThreadPoolExecutor
import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import threading
import time
import zlib

from hammer_mcp_client import HammerMcp, on_hammer_desktop


TIMEOUT = 60
REGISTRY_FIELDS = {"pid", "pipe", "hammer_bin", "game_dir", "headless", "maps", "active_map"}


def normalized(path):
    return os.path.normcase(os.path.abspath(os.path.normpath(path)))


def wait_for(read, predicate, description, timeout=TIMEOUT):
    deadline = time.monotonic() + timeout
    last = None
    while True:
        last = read()
        if predicate(last):
            return last
        if time.monotonic() >= deadline:
            raise AssertionError(f"timed out waiting for {description}: {last}")
        time.sleep(0.05)


def ready(client):
    return wait_for(lambda: client.call_json("game_config_list"),
                    lambda state: state["ready"], "headless Hammer readiness")


def instance(client, sessions):
    status = wait_for(lambda: client.call_json("hammer_status"),
                      lambda state: state["instance"]["shared_sessions"] == sessions,
                      f"{sessions} live MCP session(s)")
    return status["instance"]


def registry_record(directory, pid, maps, active_map):
    path = directory / f"{pid}.json"

    def read_record():
        try:
            record = json.loads(path.read_text(encoding="utf-8"))
        except FileNotFoundError:
            return None
        if not REGISTRY_FIELDS <= record.keys() or record["pid"] != pid or record["headless"] is not True:
            raise AssertionError(f"invalid primary registry fields: {record}")
        if not isinstance(record["pipe"], str) or not record["pipe"].startswith("\\\\.\\pipe\\"):
            raise AssertionError(f"invalid primary registry pipe: {record}")
        paths = [record["hammer_bin"], record["game_dir"], *record["maps"]]
        if any(not value or value != normalized(value) for value in paths):
            raise AssertionError(f"registry paths must be lowercase and absolute: {record}")
        if record["active_map"] and record["active_map"] not in record["maps"]:
            raise AssertionError(f"registry maps/active_map must form one consistent snapshot: {record}")
        return record

    expected = sorted(normalized(path) for path in maps)
    active = normalized(active_map) if active_map else ""
    return wait_for(read_record,
                    lambda record: record is not None and sorted(record["maps"]) == expected
                    and record["active_map"] == active,
                    f"registry metadata for pid {pid}")


def valid_png(data, width, height):
    """Validate complete PNG framing, CRCs and decompressed RGB scanlines."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return False
    offset, compressed, header, ended = 8, bytearray(), None, False
    while offset + 12 <= len(data):
        size = struct.unpack_from(">I", data, offset)[0]
        end = offset + 12 + size
        if end > len(data):
            return False
        kind = data[offset + 4:offset + 8]
        payload = data[offset + 8:offset + 8 + size]
        checksum = struct.unpack_from(">I", data, offset + 8 + size)[0]
        if zlib.crc32(kind + payload) & 0xffffffff != checksum:
            return False
        if kind == b"IHDR":
            if header is not None or size != 13 or offset != 8:
                return False
            header = struct.unpack(">IIBBBBB", payload)
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            ended = size == 0 and end == len(data)
            break
        offset = end
    if not ended or header != (width, height, 8, 2, 0, 0, 0):
        return False
    try:
        pixels = zlib.decompress(compressed)
    except zlib.error:
        return False
    stride = width * 3 + 1
    return len(pixels) == height * stride and all(pixels[row * stride] <= 4 for row in range(height))


def post_user_close(pid):
    """Send Hammer's normal window-close message, without closing any MCP input."""
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetClassNameW.restype = ctypes.c_int
    user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    user32.PostMessageW.restype = wintypes.BOOL

    def close(windows):
        for hwnd in windows:
            name = ctypes.create_unicode_buffer(64)
            if user32.GetClassNameW(hwnd, name, len(name)) and name.value == "VALVEWORLDCRAFT":
                if not user32.PostMessageW(hwnd, 0x0010, 0, 0):  # WM_CLOSE
                    raise ctypes.WinError(ctypes.get_last_error())
                return True
        return False

    if not on_hammer_desktop(pid, close):
        raise AssertionError(f"cannot find the VALVEWORLDCRAFT main window for pid {pid}")


@contextlib.contextmanager
def private_registry(local_appdata):
    original = os.environ.get("LOCALAPPDATA")
    os.environ["LOCALAPPDATA"] = str(local_appdata)
    try:
        yield local_appdata / "hammer_mcp" / "instances"
    finally:
        if original is None:
            os.environ.pop("LOCALAPPDATA", None)
        else:
            os.environ["LOCALAPPDATA"] = original


class Clients:
    def __init__(self, exe):
        self.exe = exe
        self.clients = []

    def start(self, *arguments, wait_ready=True):
        # Register before initialize: a constructor/startup failure must not leak
        # its already-started subprocess, including a launcher proxy.
        client = HammerMcp.__new__(HammerMcp)
        self.clients.append(client)
        client.__init__(exe=self.exe, headless=True, extra_args=list(arguments), timeout=TIMEOUT)
        if wait_ready:
            ready(client)
        return client

    @staticmethod
    def eof(client):
        process = getattr(client, "proc", None)
        if process is not None and process.stdin is not None and not process.stdin.closed:
            try:
                process.stdin.close()
            except OSError:
                pass

    def finish(self, client):
        self.eof(client)
        return client.proc.wait(timeout=TIMEOUT)

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        # HammerMcp.close() has a kill-on-timeout fallback. In a shared session
        # that could kill the primary while another client still owns a pipe.
        for client in self.clients:
            self.eof(client)
        hung = []
        for client in reversed(self.clients):
            process = getattr(client, "proc", None)
            if process is None:
                continue
            try:
                process.wait(timeout=TIMEOUT)
            except subprocess.TimeoutExpired:
                hung.append(process)
        for process in hung:
            process.kill()
            process.wait()
        for client in self.clients:
            reader = getattr(client, "_reader", None)
            if reader is not None:
                reader.join(timeout=5)
            process = getattr(client, "proc", None)
            if process is not None and process.stdout is not None:
                process.stdout.close()


def sealed_room(client):
    bounds = [((-144, -144, -16), (144, 144, 0)),
              ((-144, -144, 256), (144, 144, 272)),
              ((-144, -128, 0), (-128, 128, 256)),
              ((128, -128, 0), (144, 128, 256)),
              ((-144, 128, 0), (144, 144, 256)),
              ((-144, -144, 0), (144, -128, 256))]
    for mins, maxs in bounds:
        client.call("brush_create_box", {"mins": mins, "maxs": maxs,
                                         "material": "dev/dev_measuregeneric01b"})
    client.call("vmf_insert", {"vmf": 'entity\n{\n"classname" "info_player_start"\n'
                                        '"origin" "0 0 32"\n}\n'})


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", default=None)
    args = parser.parse_args()
    checks = 0

    def check(condition, message):
        nonlocal checks
        checks += 1
        if not condition:
            raise AssertionError(message)
        print("  ok:", message, flush=True)

    def conflict(client, tool, arguments, owner_pid, path):
        texts, _, error = client.call(tool, arguments, check=False)
        message = "\n".join(texts).lower().replace("/", "\\")
        matches = error and str(owner_pid) in message and "--map" in message and normalized(path) in message
        expected = f"{tool} conflict names the owning pid and relaunch --map path"
        check(matches, expected if matches else f"{expected}; isError={error}, returned texts={texts!r}")

    # Keep temporary maps on the current drive so a real relative --map path can
    # be passed even when the system temporary directory is on another drive.
    with tempfile.TemporaryDirectory(prefix="hammer_mcp_sharing_", dir=os.getcwd()) as folder:
        root = Path(folder)
        with private_registry(root / "localappdata") as registry, Clients(args.exe) as clients:
            seed = clients.start("--attach")
            seed_pid = seed.hammer_pid()
            check(instance(seed, 1) == {"pid": seed_pid, "shared_sessions": 1, "attached": False},
                  "--attach with no matching primary launches normal headless Hammer")
            config_state = seed.call_json("game_config_list")
            game = config_state["active_config"]
            status = seed.call_json("hammer_status", {"detail": "full"})
            check(status["headless"], "every primary launch is headless")
            record = registry_record(registry, seed_pid, [], "")
            check(REGISTRY_FIELDS <= record.keys() and record["pid"] == seed_pid
                  and record["pipe"].startswith("\\\\.\\pipe\\") and record["headless"] is True,
                  "primary publishes the required UTF-8 registry fields and named pipe")
            check(record["hammer_bin"] == normalized(status["hammer_bin"])
                  and record["game_dir"] == normalized(game["game_dir"]),
                  "registry identifies the normalized full Hammer bin and game directory")

            seed.call("map_new")
            path = root / "missing" / "parents" / "SharedCase.vmf"
            check(not path.parent.exists(), "map_save destination parent directories initially do not exist")
            saved = seed.call_json("map_save", {"path": str(path)})
            check(path.is_file() and normalized(saved["path"]) == normalized(path),
                  "map_save creates missing parent directories and writes a real seed VMF")
            registry_record(registry, seed_pid, [path], path)
            renamed = root / "metadata" / "Renamed.vmf"
            seed.call("map_save", {"path": str(renamed)})
            changed = registry_record(registry, seed_pid, [renamed], renamed)
            check(normalized(path) not in changed["maps"], "save-as replaces old map ownership metadata")
            seed.call("map_close")
            registry_record(registry, seed_pid, [], "")
            check(seed.call_json("hammer_status")["open_documents"] == 0,
                  "map_close clears registry maps and active_map")

            seed.call("map_new")
            sealed_room(seed)
            compile_path = root / "compile" / "missing" / "parents" / "Sealed.vmf"
            check(not compile_path.parent.exists(), "explicit compile path has missing parent directories")
            compiled = seed.call_json("map_compile", {
                "map": str(compile_path), "dry_run": False, "preset": "fast",
                "run_vis": False, "run_rad": False, "copy_to_game": False,
            })
            check(compile_path.is_file() and compiled["success"] and compiled["bsp_exists"]
                  and not compiled["leaked"] and compile_path.with_suffix(".bsp").read_bytes()[:4] == b"VBSP",
                  "real map_compile creates explicit VMF parents and produces a fresh BSP without vis/rad")
            registry_record(registry, seed_pid, [compile_path], compile_path)
            seed.call("map_close")
            template = registry_record(registry, seed_pid, [], "")
            check(clients.finish(seed) == 0, "clean idle stdin EOF closes Hammer with exit code zero")
            check(not (registry / f"{seed_pid}.json").exists(), "clean shutdown removes its primary registry record")

            # The impossible PID cannot belong to another session. Never remove
            # or rewrite unrelated registry files, even on assertion failure.
            stale_pid = 0xffffffff
            stale_path = registry / f"{stale_pid}.json"
            stale = dict(template, pid=stale_pid, pipe=r"\\.\pipe\hammer_mcp_sharing_stale",
                         maps=[normalized(path)], active_map=normalized(path), started=0)
            with stale_path.open("x", encoding="utf-8") as output:
                json.dump(stale, output)
            try:
                a = clients.start("--map", str(path))
                primary_pid = a.hammer_pid()
                check(instance(a, 1) == {"pid": primary_pid, "shared_sessions": 1, "attached": False},
                      "--map launches a primary instead of attaching to a dead registry PID")
                check(not stale_path.exists(), "discovery ignores and cleans the stale dead-PID record")
                a_record = registry_record(registry, primary_pid, [path], path)
                check(a_record["maps"] == [normalized(path)] and os.path.isabs(a_record["active_map"]),
                      "startup map ownership uses lowercase full Windows paths")

                relative_case_path = os.path.join(".", os.path.relpath(path)).swapcase()
                b = clients.start("--map", relative_case_path)
                b_instance = instance(b, 2)
                check(b_instance == {"pid": primary_pid, "shared_sessions": 2, "attached": True},
                      "same relative/case-variant --map launches a proxy to the existing Hammer PID")
                check(instance(a, 2)["attached"] is False,
                      "live session count includes primary stdin and attached status stays per-client")
                check(b.server_info["protocolVersion"] == a.server_info["protocolVersion"]
                      and b.server_info["serverInfo"] == a.server_info["serverInfo"],
                      "attached initialize transparently returns the primary MCP server identity")
                check({tool["name"] for tool in b.tools()} == {tool["name"] for tool in a.tools()},
                      "attached tools/list transparently exposes the complete tool registry")
                inserted = a.call_json("vmf_insert", {"vmf": 'entity\n{\n"classname" "light"\n'
                                                          '"targetname" "Sharing_Visible_Edit"\n'
                                                          '"origin" "0 0 64"\n}\n'})["ids"]
                objects = b.call_json("objects_list", {"classname": "light"})["objects"]
                check(any(obj["id"] in inserted and obj["targetname"] == "Sharing_Visible_Edit" for obj in objects),
                      "B objects_list sees the entity fragment inserted through A")
                texts, images, _ = b.call("view_capture", {"view": "3d", "width": 160, "height": 100, "format": "png"})
                capture = json.loads(texts[0])
                check(len(images) == 1 and images[0][0] == "image/png"
                      and valid_png(images[0][1], capture["width"], capture["height"]),
                      "attached image transport preserves a complete decodable PNG")

                # Match the next request id in two independent MCP sessions.
                # Responses must stay on their originating stream even when
                # both clients enqueue UI-thread tools at the same time.
                request_id = max(a._id, b._id)
                for client in (a, b):
                    while client._id < request_id:
                        client.request("ping")
                together = threading.Barrier(2, timeout=TIMEOUT)

                def concurrent_reads(client):
                    reads = []
                    for _ in range(3):
                        together.wait()
                        state = client.call_json("hammer_status")["instance"]
                        together.wait()
                        objects = client.call_json("object_get", {"ids": inserted})["objects"]
                        reads.append((state, objects))
                    return reads

                with ThreadPoolExecutor(max_workers=2) as executor:
                    a_reads = executor.submit(concurrent_reads, a)
                    b_reads = executor.submit(concurrent_reads, b)
                    primary_reads, attached_reads = a_reads.result(), b_reads.result()
                for reads, is_attached in ((primary_reads, False), (attached_reads, True)):
                    check(all(state == {"pid": primary_pid, "shared_sessions": 2, "attached": is_attached}
                              and {obj["id"] for obj in objects} == set(inserted)
                              for state, objects in reads),
                          f"concurrent shared tools preserve request routing and attached={is_attached}")
                a.call("map_save")

                separate = clients.start("--attach", "--new-instance")
                separate_pid = separate.hammer_pid()
                check(instance(separate, 1) == {"pid": separate_pid, "shared_sessions": 1, "attached": False}
                      and separate_pid != primary_pid,
                      "--new-instance forces a separate primary without opening an owned map")
                registry_record(registry, separate_pid, [], "")
                conflict(separate, "map_open", {"path": str(path).swapcase()}, primary_pid, path)
                separate.call("map_new")
                original = path.read_bytes()
                conflict(separate, "map_save", {"path": str(path)}, primary_pid, path)
                check(not separate.call_json("map_info")["path"] and path.read_bytes() == original,
                      "conflicting save leaves the new map unnamed and preserves the owner's VMF")
                conflict(separate, "map_compile", {"map": str(path), "dry_run": False,
                                                   "run_vis": False, "run_rad": False}, primary_pid, path)
                registry_record(registry, primary_pid, [path], path)
                registry_record(registry, separate_pid, [], "")

                preferred = clients.start("--attach", "--map", relative_case_path)
                check(instance(preferred, 3) == {"pid": primary_pid, "shared_sessions": 3, "attached": True},
                      "--attach --map prefers the map owner over a newer same-game primary")
                check(clients.finish(preferred) == 0, "map-preferred attached launcher closes cleanly")
                instance(a, 2)

                alias = clients.start("--attach-or-launch", "--game", game["name"].swapcase(),
                                      "--hammer-bin", a_record["hammer_bin"].swapcase())
                check(instance(alias, 2)["pid"] == separate_pid and instance(alias, 2)["attached"],
                      "--attach-or-launch accepts case-insensitive bin/game names and chooses the newest primary")
                attached = clients.start("--attach", "--game", game["game_dir"].swapcase())
                check(instance(attached, 3)["pid"] == separate_pid and instance(attached, 3)["attached"],
                      "--attach matches an explicit game directory and counts all live pipe sessions")
                check(instance(separate, 3)["attached"] is False,
                      "newest primary keeps its own stdin in the shared session count")
                check(clients.finish(alias) == 0 and clients.finish(attached) == 0,
                      "closing attached launchers exits cleanly without closing their primary")
                check(instance(separate, 1)["pid"] == separate_pid,
                      "newest primary remains usable after both attached sessions disconnect")
                separate.call("map_close", {"discard_changes": True})
                check(clients.finish(separate) == 0, "independent primary closes cleanly after its final stdin EOF")
                check(not (registry / f"{separate_pid}.json").exists()
                      and (registry / f"{primary_pid}.json").exists(),
                      "shutdown removes only its own record, preserving another live primary")

                check(clients.finish(b) == 0, "B proxy exits cleanly on stdin EOF")
                check(instance(a, 1)["pid"] == primary_pid and a.call_json("map_info")["path"],
                      "A remains usable after B closes")

                alternative = next((config for config in config_state["configs"]
                                    if normalized(config["game_dir"]) != normalized(game["game_dir"])
                                    and (Path(config["game_dir"]) / "gameinfo.txt").is_file()), None)
                if alternative is not None:
                    other = clients.start("--attach", "--game", alternative["name"])
                    other_pid = other.hammer_pid()
                    check(instance(other, 1) == {"pid": other_pid, "shared_sessions": 1, "attached": False}
                          and other_pid != primary_pid,
                          "--attach launches normally when no primary matches the requested other game")
                    registry_record(registry, other_pid, [], "")
                    same_game = clients.start("--attach", "--game", game["name"])
                    check(instance(same_game, 2)["pid"] == primary_pid,
                          "explicit --game ignores a newer primary for another game")
                    other_game = clients.start("--attach-or-launch", "--game", alternative["game_dir"])
                    check(instance(other_game, 2)["pid"] == other_pid,
                          "directory selector attaches to the matching other-game primary")
                    check(clients.finish(same_game) == 0 and clients.finish(other_game) == 0,
                          "both game-filtered proxy launchers close cleanly")
                    check(clients.finish(other) == 0, "other-game primary closes cleanly after its final session")
                else:
                    print("  skip: installed inventory has no second game directory with gameinfo.txt", flush=True)

                c = clients.start("--attach")
                check(instance(c, 2) == {"pid": primary_pid, "shared_sessions": 2, "attached": True},
                      "C --attach reuses the remaining matching primary")
                clients.eof(a)  # Deliberately do not call HammerMcp.close(): it may kill on timeout.
                check(instance(c, 1)["pid"] == primary_pid and a.proc.wait(timeout=TIMEOUT) == 0,
                      "Hammer outlives the client that started it while C still owns a session")
                check(any(obj["id"] in inserted for obj in c.call_json("objects_list", {"classname": "light"})["objects"]),
                      "C can still execute tools against the shared map after A stdin closes")
                check(clients.finish(c) == 0, "last attached launcher exits cleanly on EOF")
                wait_for(lambda: on_hammer_desktop(primary_pid, list), lambda windows: not windows, "Hammer to exit")
                check(not (registry / f"{primary_pid}.json").exists(),
                      "last-session shutdown removes the shared primary registry record")
                check(not list(registry.glob("*.json")), "all test-owned primary records are removed without touching the real registry")

                launch_together = threading.Barrier(2, timeout=TIMEOUT)

                def concurrent_start():
                    launch_together.wait()
                    return clients.start("--map", str(path), wait_ready=False)

                # Do not send tools until both initialize handshakes complete:
                # startup discovery/publication must itself choose one primary.
                with ThreadPoolExecutor(max_workers=2) as executor:
                    starts = [executor.submit(concurrent_start) for _ in range(2)]
                    racers = [start.result() for start in starts]
                for client in racers:
                    ready(client)
                race_states = [instance(client, 2) for client in racers]
                race_pid = race_states[0]["pid"]
                check(all(state["pid"] == race_pid for state in race_states)
                      and {state["attached"] for state in race_states} == {False, True},
                      "simultaneous same-map launches choose exactly one primary and one attached session")
                registry_record(registry, race_pid, [path], path)
                check(len(list(registry.glob("*.json"))) == 1,
                      "simultaneous startup publishes exactly one primary registry record")
                for client in racers:
                    clients.eof(client)
                exit_codes = [client.proc.wait(timeout=TIMEOUT) for client in racers]
                check(exit_codes == [0, 0], "both simultaneous-launch clients exit cleanly after both stdin EOFs")
                check(not list(registry.glob("*.json")), "simultaneous-launch shutdown leaves no registry records")

                user_primary = clients.start("--map", str(path))
                user_attached = clients.start("--attach")
                user_pid = user_primary.hammer_pid()
                check(instance(user_primary, 2) == {"pid": user_pid, "shared_sessions": 2, "attached": False}
                      and instance(user_attached, 2) == {"pid": user_pid, "shared_sessions": 2, "attached": True}
                      and not user_primary.call_json("map_info")["modified"],
                      "user-close scenario has two live sessions and an already-saved unmodified map")
                post_user_close(user_pid)
                user_clients = (user_primary, user_attached)
                for client in user_clients:
                    client.proc.wait(timeout=TIMEOUT)
                    client._reader.join(timeout=TIMEOUT)
                check(all(not client.proc.stdin.closed for client in user_clients),
                      "closing Hammer's window exits both primary and proxy without client stdin EOF")
                check(all(not client._reader.is_alive() and client._responses.get("__eof__") is True
                          for client in user_clients),
                      "user window close ends both MCP output streams")
                check(not list(registry.glob("*.json")), "user window close removes its primary registry record")
            finally:
                stale_path.unlink(missing_ok=True)
    print(f"\nall {checks} sharing checks passed", flush=True)


if __name__ == "__main__":
    main()
