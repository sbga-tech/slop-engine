"""End-to-end core tools against a real headless Hammer (no mocks).

Run: python test_core.py [--exe <game>/bin/x64/hammer_mcp.exe]
Covers headless game-config startup, native VMF insertion/serialization, filters,
selection, transforms, empty/usable history, menus/grid and save/reopen fidelity.
"""
import argparse
import contextlib
import difflib
import json
import math
import os
import re
import tempfile
import time

from hammer_mcp_client import HammerMcp, McpError


MATERIAL = "dev/dev_measuregeneric01b"


def box_vmf(mins=(0, 0, 0), maxs=(64, 32, 16), solid_id=101, face_id=201):
    x0, y0, z0 = mins
    x1, y1, z1 = maxs
    planes = [
        ([(x0, y1, z1), (x1, y1, z1), (x1, y0, z1)], "1 0 0", "0 -1 0"),
        ([(x0, y0, z0), (x1, y0, z0), (x1, y1, z0)], "1 0 0", "0 -1 0"),
        ([(x0, y1, z1), (x0, y0, z1), (x0, y0, z0)], "0 1 0", "0 0 -1"),
        ([(x1, y1, z0), (x1, y0, z0), (x1, y0, z1)], "0 1 0", "0 0 -1"),
        ([(x1, y1, z1), (x0, y1, z1), (x0, y1, z0)], "1 0 0", "0 0 -1"),
        ([(x1, y0, z0), (x0, y0, z0), (x0, y0, z1)], "1 0 0", "0 0 -1"),
    ]
    text = f'solid\n{{\n"id" "{solid_id}"\n'
    for index, (points, u, v) in enumerate(planes):
        plane = " ".join("(" + " ".join(str(value) for value in point) + ")" for point in points)
        text += (f'side\n{{\n"id" "{face_id + index}"\n"plane" "{plane}"\n'
                 f'"material" "{MATERIAL}"\n"uaxis" "[{u} 0] 0.25"\n'
                 f'"vaxis" "[{v} 0] 0.25"\n"rotation" "0"\n'
                 '"lightmapscale" "16"\n"smoothing_groups" "0"\n}\n')
    return text + "}\n"


def point_vmf(entity_id=102):
    return (f'entity\n{{\n"id" "{entity_id}"\n"classname" "light"\n'
            '"targetname" "Core_Test_Light"\n"origin" "128 32 32"\n'
            '"_light" "255 200 100 400"\n"angles" "0 0 0"\n}\n')


def near(a, b, tolerance=1e-3):
    return len(a) == len(b) and all(abs(x - y) <= tolerance for x, y in zip(a, b))


def bounds_are(obj, mins, maxs):
    return near(obj["bounds"]["mins"], mins) and near(obj["bounds"]["maxs"], maxs)


def ids(result):
    return [obj["id"] for obj in result["objects"]]


def get(h, object_id, detail="full"):
    return h.call_json("object_get", {"ids": [object_id], "detail": detail})["objects"][0]


def list_ids(h, **filters):
    return ids(h.call_json("objects_list", filters))


def uv(face, point):
    return [sum(face[axis][i] * point[i] for i in range(3)) / face["scale"][index] + face[axis][3]
            for index, axis in enumerate(("uaxis", "vaxis"))]


def native_semantics(text):
    """Parse VMF as an unordered multiset of keys/chunks, preserving duplicates.

    Hammer may reorder native keyvalues and sibling chunks when loading/saving;
    that is not a change to map data. Editor color is the sole excluded value:
    Hammer recomputes that UI default from entity/visgroup state after attachment.
    Geometry, material/UV values, ids, keys and all other editor structure remain.
    This is a test comparison, not a canonical serializer or an output mode.
    """
    tokens = []
    position = 0
    pattern = r'\s+|//[^\r\n]*|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+'
    for match in re.finditer(pattern, text):
        if match.start() != position:
            raise AssertionError(f"invalid VMF token at offset {position}")
        position = match.end()
        token = match.group()
        if token.isspace() or token.startswith("//"):
            continue
        if token in ("{", "}"):
            tokens.append((token, token))
        elif token.startswith('"'):
            value = re.sub(r'\\(["\\])', r'\1', token[1:-1])
            tokens.append(("text", value))
        else:
            tokens.append(("text", token))
    if position != len(text):
        raise AssertionError(f"invalid VMF token at offset {position}")
    index = 0

    def sequence(chunk=None):
        nonlocal index
        entries = []
        while index < len(tokens):
            token_type, key = tokens[index]
            index += 1
            if token_type == "}":
                if chunk is None:
                    raise AssertionError("unexpected VMF closing brace")
                return tuple(sorted(entries))
            if token_type != "text" or index == len(tokens):
                raise AssertionError("expected VMF key/chunk name followed by value or opening brace")
            value_type, value = tokens[index]
            index += 1
            if value_type == "{":
                entries.append(("chunk", key, sequence(key)))
            elif value_type == "text":
                if not (chunk is not None and chunk.lower() == "editor" and key.lower() == "color"):
                    entries.append(("key", key, value))
            else:
                raise AssertionError("expected VMF value or opening brace")
        if chunk is not None:
            raise AssertionError(f"missing closing brace for VMF chunk {chunk}")
        return tuple(sorted(entries))

    return sequence()


def world_keys(h):
    """Read stored worldspawn keys through Hammer's native serializer."""
    world_chunks = [entry[2] for entry in native_semantics(h.call_json("vmf_export", {"all": True})["vmf"])
                    if entry[:2] == ("chunk", "world")]
    if len(world_chunks) != 1:
        raise AssertionError("native all-map export must contain exactly one world chunk")
    return {key: value for kind, key, value in world_chunks[0] if kind == "key"}


def snapshot(h, object_ids):
    """Stable map data; helper ids/selection/visibility are runtime editor state."""
    objects = h.call_json("object_get", {"ids": object_ids, "detail": "full"})["objects"]
    result = []
    for obj in objects:
        record = {key: obj[key] for key in ("id", "kind", "parent", "bounds")}
        if obj["kind"] == "solid":
            record["faces"] = sorted(obj["faces"], key=lambda face: face["id"])
        if obj["kind"] == "entity":
            record.update({key: obj[key] for key in ("classname", "name", "origin", "point", "keys")})
        result.append(record)
    return sorted(result, key=lambda obj: obj["id"])


def approximately_equal(a, b):
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(approximately_equal(a[key], b[key]) for key in a)
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(approximately_equal(x, y) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=1e-5, abs_tol=1e-3)
    return a == b


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", default=None)
    parser.add_argument("--config", required=True, help="Name of a configuration in GameConfig.txt other than the first.")
    args = parser.parse_args()
    checks = 0

    def check(condition, message):
        nonlocal checks
        checks += 1
        if not condition:
            raise AssertionError(message)
        print("  ok:", message)

    def error(h, tool, arguments, message):
        try:
            h.call(tool, arguments)
        except McpError as exc:
            check(True, message)
            return str(exc)
        else:
            check(False, message)

    def wait_config_state(h, predicate, description, deadline=None):
        if deadline is None:
            deadline = time.monotonic() + 25
        state = None
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise AssertionError(f"timed out waiting for {description}: {state}")
            state = h.call_json("game_config_list", timeout=min(5, remaining))
            if predicate(state):
                return state
            time.sleep(min(0.05, max(0, deadline - time.monotonic())))

    # Not the first configuration, so that a fallback cannot pass for a selection.
    target_name = args.config
    # Every startup session is headless and context-managed; stdin EOF closes its
    # process even when an assertion fails. Never show the game selector on desktop.
    with HammerMcp(exe=args.exe, headless=True, extra_args=["--game", target_name], timeout=25) as startup:
        inventory = startup.call_json("game_config_list")
        check(bool(inventory["configs"]) and all({"index", "name", "game_dir", "fgds"} <= config.keys() for config in inventory["configs"]), "startup config list exposes index/name/game directory/FGDs")
        target = next(config for config in inventory["configs"] if config["name"] == target_name)
        target_game_dir = target["game_dir"]
        target_index = target["index"]
        check(bool(target_game_dir) and isinstance(target["fgds"], list), "the configuration supplies its actual game directory and FGDs")
        named = wait_config_state(startup, lambda state: state["ready"], "named configuration startup")
        check(named["active_config"]["name"] == target_name, "headless --game resolves a configured game name")
        check(startup.call_json("hammer_status")["headless"], "named configuration launch remains headless")
        rejected = error(startup, "game_config_select", {"name": target_name}, "runtime game-config switching is rejected after startup")
        check("--game" in rejected, "late config selection explains how to relaunch with --game")

    with HammerMcp(exe=args.exe, headless=True, extra_args=["--game", target_game_dir], timeout=25) as startup:
        directory = wait_config_state(startup, lambda state: state["ready"], "game-directory configuration startup")
        check(directory["active_config"]["name"] == target_name and os.path.normcase(os.path.normpath(directory["active_config"]["game_dir"])) == os.path.normcase(os.path.normpath(target_game_dir)), "headless --game resolves an actual configured game directory")
        check(startup.call_json("hammer_status")["headless"], "game-directory launch remains headless")

    name_deadline = time.monotonic() + 25
    with HammerMcp(exe=args.exe, headless=True, extra_args=["-chooseconfig"], timeout=25) as startup:
        pending = wait_config_state(startup, lambda state: state["pending_selection"] or state["ready"], "hidden startup game-selection dialog", name_deadline)
        check(pending["pending_selection"] and not pending["ready"], "worker config list is callable before Hammer readiness while the headless selector is pending")
        check(any(config["name"] == target_name for config in pending["configs"]), "pre-ready config inventory includes the configuration")
        status_started = time.monotonic()
        status_texts, _, status_error = startup.call("hammer_status", timeout=2, check=False)
        status_message = "\n".join(status_texts)
        check(status_error and "game_config_list" in status_message and "game_config_select" in status_message, "normal tools report actionable startup selection errors while the headless dialog is pending")
        check(time.monotonic() - status_started < 2, "pending startup status fails promptly instead of blocking the worker queue")
        unknown = error(startup, "game_config_select", {"name": "__hammer_mcp_unknown_config__"}, "unknown startup configuration name is rejected")
        check("game_config_list" in unknown, "unknown startup name error points to the available configuration list")
        after_unknown = startup.call_json("game_config_list")
        check(after_unknown["pending_selection"] and not after_unknown["ready"], "unknown startup name leaves the selector pending")
        ambiguous = error(startup, "game_config_select", {"name": target_name, "index": target_index}, "ambiguous startup selectors are rejected")
        check("exactly one" in ambiguous.lower(), "ambiguous startup selection explains the one-selector requirement")
        after_ambiguous = startup.call_json("game_config_list")
        check(after_ambiguous["pending_selection"] and not after_ambiguous["ready"], "ambiguous startup selectors leave the selector pending")
        selected = startup.call_json("game_config_select", {"name": target_name})
        check(selected["selected_config"]["name"] == target_name, "worker config selector accepts the explicit startup game name")
        chosen = wait_config_state(startup, lambda state: state["ready"], "explicit headless game selection", name_deadline)
        check(chosen["active_config"]["name"] == target_name and not chosen["pending_selection"], "hidden startup selector activates the requested configuration and finishes")
        check(startup.call_json("hammer_status")["headless"], "forced startup selector never requires a normal-mode launch")
        late_name = error(startup, "game_config_select", {"name": target_name}, "name selector is unavailable after forced-dialog startup finishes")
        check("--game" in late_name, "late name selector directs the caller to --game")

    for selector, label in (({"index": target_index}, "file-order index"), ({"game_dir": target_game_dir}, "game directory")):
        deadline = time.monotonic() + 25
        with HammerMcp(exe=args.exe, headless=True, extra_args=["-chooseconfig"], timeout=25) as startup:
            pending = wait_config_state(startup, lambda state: state["pending_selection"] or state["ready"], f"hidden selector for {label}", deadline)
            check(pending["pending_selection"] and not pending["ready"], f"{label} selection starts with a pending headless dialog")
            selected = startup.call_json("game_config_select", selector)
            check(selected["selected_config"]["index"] == target_index and selected["selected_config"]["name"] == target_name, f"startup selection resolves the requested {label}")
            chosen = wait_config_state(startup, lambda state: state["ready"], f"startup selected by {label}", deadline)
            check(chosen["active_config"]["index"] == target_index and not chosen["pending_selection"], f"{label} selector activates the configuration and finishes startup")
            late = error(startup, "game_config_select", selector, f"{label} selector is rejected after readiness")
            check("--game" in late, f"late {label} selector explains relaunching with --game")
            check(startup.call_json("hammer_status")["headless"], f"{label} selector session remains headless")

    fallback_started = time.monotonic()
    fallback_deadline = fallback_started + 25
    with HammerMcp(exe=args.exe, headless=True, extra_args=["-chooseconfig"], timeout=25) as startup:
        pending = wait_config_state(startup, lambda state: state["pending_selection"] or state["ready"], "unselected hidden game selector", fallback_deadline)
        check(pending["pending_selection"] and not pending["ready"], "forced headless selector is initially pending without an explicit selection")
        fallback = wait_config_state(startup, lambda state: state["ready"], "headless selector's automatic fallback", fallback_deadline)
        check(fallback["active_config"]["index"] == fallback["configs"][0]["index"] and not fallback["pending_selection"], "unselected headless dialog automatically falls back to the first file-order configuration")
        check(time.monotonic() - fallback_started < 25, "headless selection fallback reaches readiness within the bounded 25-second session")
        check(startup.call_json("hammer_status")["headless"], "automatic fallback session remains headless")

    with tempfile.TemporaryDirectory(prefix="hammer_mcp_core_") as folder, contextlib.ExitStack() as clients:
        log_path = os.path.join(folder, "core.log")
        h = clients.enter_context(HammerMcp(exe=args.exe, headless=True, log_file=log_path))
        default_config = wait_config_state(h, lambda state: state["ready"], "default headless startup")
        check(default_config["active_config"]["index"] == default_config["configs"][0]["index"], "headless startup without --game automatically selects the first file-order configuration")
        status = h.call_json("hammer_status")
        check(status["ready"] and status["headless"], "real Hammer is ready and headless")
        check("documents" not in status and "hammer_bin" not in status, "status defaults to compact map/readiness information")
        detailed_status = h.call_json("hammer_status", {"detail": "full"})
        check("documents" in detailed_status and "hammer_bin" in detailed_status, "full status opts into environment and document diagnostics")
        with open(log_path, encoding="utf-8") as log:
            check(re.search(r"MCP schema self-check: \d+ tools checked, 0 malformed schemas", log.read()) is not None, "startup debug self-check validates every registered tool schema")
        tools = {tool["name"]: tool for tool in h.tools()}
        for name in ("objects_list", "object_get", "objects_delete", "objects_transform", "objects_duplicate",
                     "selection_get", "selection_set", "selection_clear", "select_where", "vmf_export", "vmf_insert"):
            check(name in tools, f"{name} is registered")

        new_texts, _, _ = h.call("map_new")
        check("dispfilters" not in "\n".join(new_texts).lower(), "map_new loads the displacement filters")
        initial_map = h.call_json("vmf_export", {"all": True})["vmf"]
        initial_info = h.call_json("map_info")
        check(initial_info["title"] == "Untitled", "new document title is its real unsaved identity, not a view suffix")
        invalid_calls = [
            ("brush_carve", {"carver_ids": [123], "target_ids": [456]}, {"$.carver_ids", "$.target_ids"}),
            ("grid_set", {"spacing": 16, "snap": "false", "spcaing": 32}, {"$.snap", "$.spcaing"}),
            ("vmf_insert", {}, {"$.vmf"}),
            ("selection_set", {"ids": [1.5], "mode": "invalid"}, {"$.ids[0]", "$.mode"}),
            ("objects_list", {"in_box": {"mins": [0, "bad"], "maxs": [1, 1, 1, 1], "typo": True}},
             {"$.in_box.mins", "$.in_box.mins[1]", "$.in_box.maxs", "$.in_box.typo"}),
            ("objects_transform", {"rotate": {"axis": [0, 1], "angle": "bad", "typo": 1}, "scale": "large"},
             {"$.rotate", "$.rotate.axis", "$.rotate.angle", "$.rotate.typo", "$.scale"}),
            ("entity_set", {"id": initial_info["world_id"], "keyvalues": {"message": []}}, {"$.keyvalues.message"}),
            ("entity_set", {"id": initial_info["world_id"], "spawnflags": [True]}, {"$.spawnflags", "$.spawnflags[0]"}),
            ("entity_set", {"id": initial_info["world_id"], "spawnflags": -1}, {"$.spawnflags"}),
        ]
        for tool, arguments, expected_paths in invalid_calls:
            rejected = h.call_raw(tool, arguments)
            problem = json.loads(rejected["content"][0]["text"])
            check(rejected["isError"] and expected_paths <= {item["path"] for item in problem["violations"]},
                  f"{tool} rejects every invalid argument with its JSON path")
            check(all("expected" in item for item in problem["violations"]) and
                  set(problem["accepted_properties"]) == set(tools[tool]["inputSchema"]["properties"]),
                  f"{tool} validation reports expected schemas and accepted property names")
            if tool == "vmf_insert":
                expected = problem["violations"][0]["expected"]
                check(expected["required"] == ["vmf"] and expected["properties"]["vmf"]["type"] == "string",
                      "missing-property diagnostics include a valid expected JSON Schema fragment")
            check(h.call_json("vmf_export", {"all": True})["vmf"] == initial_map and
                  h.call_json("map_info") == initial_info and h.call_json("selection_get")["ids"] == [],
                  f"{tool} invalid arguments have no map, save-state or selection side effects")
        rejected_root = h.request("tools/call", {"name": "map_new", "arguments": [1]})
        root_problem = json.loads(rejected_root["content"][0]["text"])
        check(rejected_root["isError"] and root_problem["violations"][0]["path"] == "$" and
              h.call_json("hammer_status")["open_documents"] == 1, "non-object arguments are rejected instead of silently creating another map")
        empty_undo = error(h, "undo", {}, "undo on a fresh map is rejected")
        empty_redo = error(h, "redo", {}, "redo on a fresh map is rejected")
        check("nothing to undo" in empty_undo.lower() and "nothing to redo" in empty_redo.lower(), "empty history reports the unavailable undo/redo operation")
        history_id = h.call_json("vmf_insert", {"vmf": box_vmf(solid_id=401, face_id=501)})["ids"][0]
        undone = h.call_json("undo")
        check(undone["title"] == "Untitled" and h.call_json("map_info")["title"] == "Untitled", "undo reports the real document title without the active view suffix")
        check(list_ids(h) == [], "undo consumes the available history step")
        exhausted_undo = error(h, "undo", {}, "undo after exhausting history is rejected")
        check("nothing to undo" in exhausted_undo.lower(), "exhausted undo reports an actionable empty-history error")
        h.call("redo")
        check(list_ids(h) == [history_id], "redo remains usable after rejected empty undo")
        exhausted_redo = error(h, "redo", {}, "redo after exhausting history is rejected")
        check("nothing to redo" in exhausted_redo.lower(), "exhausted redo reports an actionable empty-history error")
        h.call("objects_transform", {"ids": [history_id], "translate": [8, 0, 0]})
        check(bounds_are(get(h, history_id), [8, 0, 0], [72, 32, 16]), "editing remains usable after rejected empty redo")
        h.call("undo")
        check(bounds_are(get(h, history_id), [0, 0, 0], [64, 32, 16]), "history remains usable after the empty-redo error")
        h.call("map_close", {"discard_changes": True})

        # Native loading emits one warning per illegally assigned child. Include
        # duplicate descriptions to exercise deduplication as well as the line cap.
        warning_vmf = ('versioninfo\n{\n"formatversion" "100"\n}\n'
                       'visgroups\n{\nvisgroup\n{\n"name" "Illegal"\n"visgroupid" "1"\n'
                       '"color" "100 100 100"\n}\n}\nworld\n{\n"id" "1"\n"classname" "worldspawn"\n}\n')
        for index in range(16):
            child = box_vmf(solid_id=200 + index, face_id=1000 + index * 6)
            child = child[:-2] + 'editor\n{\n"visgroupid" "1"\n}\n}\n'
            name = str(index) if index < 13 else "repeat"
            warning_vmf += (f'entity\n{{\n"id" "{500 + index}"\n"classname" "func_detail"\n'
                            f'"targetname" "Warnings_{name}"\n' + child + '}\n')
        warning_path = os.path.join(folder, "messages.vmf")
        with open(warning_path, "w", encoding="utf-8") as fixture:
            fixture.write(warning_vmf)
        h.call("messages_get", {"limit": 0, "clear": True})
        warning_texts, _, _ = h.call("map_open", {"path": warning_path})
        block = next(text for text in warning_texts if text.startswith("Hammer messages:"))
        check(len(block.splitlines()) == 12 and "... 5 more" in block and
              block.count("'Warnings_repeat - func_detail'") == 1,
              "real native warnings are deduplicated and capped at the last ten unique lines: " + block)
        raw_messages = h.call_json("messages_get", {"limit": 100})["messages"]
        check(sum("'Warnings_repeat - func_detail'" in message for message in raw_messages) == 3 and
              len(h.call_json("messages_get")["messages"]) == 10,
              "explicit message history retains diagnostics while its default read is bounded")
        h.call("map_close", {"discard_changes": True})
        batch_warning = h.call_json("batch", {"calls": [{"tool": "map_open", "arguments": {"path": warning_path}}]})["results"][0]
        check(batch_warning["result"]["title"] == "messages.vmf" and
              batch_warning["content"][0].startswith("Hammer messages:") and
              len(batch_warning["content"][0].splitlines()) == 12,
              "batch keeps parsed primary results stable while carrying bounded native messages separately")
        h.call("map_close", {"discard_changes": True})

        h.call("map_new")
        boxes = [{"tool": "brush_create_box", "arguments": {"mins": [i * 96, 0, 0],
                  "maxs": [i * 96 + 64, 64, 64], "material": MATERIAL}} for i in range(3)]
        batched = h.call_json("batch", {"calls": boxes, "undo_name": "Core batch boxes"})
        batch_ids = [entry["result"]["ids"][0] for entry in batched["results"]]
        check(len(batch_ids) == 3 and set(list_ids(h)) == set(batch_ids) and batched["errors"] == 0,
              "one batch creates several real boxes and returns parsed per-call ids")
        check(batched["undo_mode"] == "per_call" and batched["undo_name"] == "Core batch boxes" and not batched["stopped"],
              "batch explicitly reports native per-call undo semantics")
        h.call("undo")
        check(set(list_ids(h)) == set(batch_ids[:-1]), "batch edits retain one native undo step per call")
        h.call("redo")
        check(set(list_ids(h)) == set(batch_ids), "batch per-call undo remains redoable")
        integral_selection = h.call_json("selection_set", {"ids": [float(batch_ids[0])]})
        check(integral_selection["ids"] == [batch_ids[0]] and h.call_json("grid_set", {"spacing": 16.0})["spacing"] == 16,
              "JSON Schema integer arguments accept mathematically integral numeric values consistently")
        invalid_batch = h.call_raw("batch", {"calls": [boxes[0], {"arguments": {}}]})
        check(invalid_batch["isError"] and "$.calls[1].tool" in invalid_batch["content"][0]["text"] and
              set(list_ids(h)) == set(batch_ids), "batch structure is fully validated before the first edit")
        stopped_raw = h.call_raw("batch", {"calls": [{"tool": "grid_set", "arguments": {"snap": "bad"}}, boxes[0]]})
        stopped = json.loads(stopped_raw["content"][0]["text"])
        check(stopped_raw["isError"] and stopped["stopped"] and len(stopped["results"]) == 1 and
              stopped["results"][0]["error"]["violations"][0]["path"] == "$.snap" and set(list_ids(h)) == set(batch_ids),
              "batch validates inner calls and stops before subsequent edits by default")
        continued_raw = h.call_raw("batch", {"stop_on_error": False, "calls": [
            {"tool": "batch", "arguments": {"calls": boxes}}, {"tool": "__unknown_tool__"},
            {"tool": "objects_delete", "arguments": {"ids": [-1]}}, boxes[0]]})
        continued = json.loads(continued_raw["content"][0]["text"])
        check(continued_raw["isError"] and continued["errors"] == 3 and not continued["stopped"] and
              len(continued["results"]) == 4 and "Nested batch" in continued["results"][0]["error"] and
              len(list_ids(h)) == 4, "batch forbids nesting, captures unknown/native errors and can continue after failures")
        compact_edit = h.call_json("objects_transform", {"ids": [batch_ids[0]], "translate": [0.123456, -0.00001, 0]})
        compact_raw = h.call_raw("object_get", {"ids": [batch_ids[0]]})["content"][0]["text"]
        compact_object = json.loads(compact_raw)["objects"][0]
        check(compact_edit == {"ids": [batch_ids[0]], "count": 1} and "faces" not in compact_object,
              "edits return only ids/count and object_get defaults to summary")
        check(compact_object["bounds"]["mins"] == [0.123, 0, 0] and "\n" not in compact_raw and
              not re.search(r"\.\d{4,}", compact_raw) and ": " not in compact_raw and "-0" not in compact_raw,
              "JSON output is minified, floats are rounded to three decimals and negative zero is normalized")
        compact_list = h.call_json("objects_list")
        expanded_list = h.call_json("objects_list", {"fields": ["bounds", "parent"]})
        check(all(set(item) == {"id", "kind"} for item in compact_list["objects"]) and
              all({"bounds", "parent"} <= item.keys() for item in expanded_list["objects"]),
              "objects_list is compact by default with explicitly requested extra fields")
        check("objects" not in h.call_json("selection_get") and
              "objects" in h.call_json("selection_get", {"detail": "full"}), "selected object records require explicit full detail")
        many = h.call_json("batch", {"calls": [{"tool": "brush_create_box", "arguments": {
            "mins": [i * 80, 256, 0], "maxs": [i * 80 + 64, 320, 64], "material": MATERIAL}} for i in range(51)]})
        page = h.call_json("objects_list")
        check(len(many["results"]) == 51 and page["total"] == 55 and len(page["objects"]) == 50 and page["truncated"],
              "default object listing is bounded to 50 results with total and truncation")
        model_id = h.call_json("vmf_insert", {"vmf": 'entity\n{\n"classname" "prop_dynamic"\n"targetname" "Core_Model"\n"model" "models/props_c17/oildrum001.mdl"\n"origin" "0 0 96"\n}\n'})["ids"][0]
        model_summary = h.call_json("objects_list", {"classname": "prop_dynamic"})["objects"][0]
        check(model_summary == {"id": model_id, "kind": "entity", "classname": "prop_dynamic",
              "targetname": "Core_Model", "model": "models/props_c17/oildrum001.mdl"},
              "compact entity listings expose classname, targetname and model without object_get")
        h.call("map_close", {"discard_changes": True})

        info = h.call_json("map_new")
        check(info["object_counts"]["solid"] == 0 and info["object_counts"]["entity"] == 0, "new map has no solids/entities")
        check(list_ids(h) == [], "default list excludes the world")
        check(list_ids(h, kind="world") == [info["world_id"]], "world kind is explicitly queryable")
        grid = h.call_json("grid_set", {"spacing": 16, "snap": False})
        check(grid == {"spacing": 16, "snap": False}, "grid spacing and snap can both be set")
        check(h.call_json("map_info")["grid_spacing"] == 16, "grid spacing reads back in map info")
        error(h, "grid_set", {"spacing": 3}, "invalid grid spacing is rejected")
        commands = h.call_json("command_list", {"limit": 10000})["commands"]
        command_page = h.call_json("command_list")
        check(command_page["total"] == len(commands) and len(command_page["commands"]) == min(50, len(commands)) and
              command_page["truncated"] == (len(commands) > 50), "command_list defaults to a bounded first page with total and truncation")
        check(h.call_json("command_list", {"limit": 2, "offset": 3})["commands"] == commands[3:5],
              "command_list pagination preserves menu order")
        check(bool(commands) and all({"id", "path", "enabled", "checked"} <= command.keys() for command in commands), "runtime menu commands include state and paths")
        snap_commands = [command for command in commands if "snap" in command["path"].lower() and "grid" in command["path"].lower() and command["enabled"]]
        check(bool(snap_commands), "runtime menu exposes an enabled snap-to-grid command")
        command = snap_commands[0]
        check(h.call_json("command_run", {"id": command["id"]})["handled"], "command_run routes a numeric menu command")
        check(h.call_json("map_info")["snap"], "numeric snap command changed document state")
        check(h.call_json("command_run", {"path": command["path"]})["handled"], "command_run routes an exact menu path")
        check(not h.call_json("map_info")["snap"], "path command toggled snap back")
        check(all("grid" in command["path"].lower() for command in h.call_json("command_list", {"filter": "grid"})["commands"]), "command_list substring filter")
        error(h, "command_run", {"id": -1}, "unknown command is rejected")
        grid_command = next(command for command in commands if command["id"] == 32796)
        show_grid_before = h.call_json("map_info")["show_grid"]
        check(grid_command["enabled"] and grid_command["checked"] == show_grid_before, "Grid command 32796 checked state matches map_info.show_grid")
        try:
            check(h.call_json("command_run", {"id": 32796})["handled"], "Grid command 32796 is handled")
            check(h.call_json("map_info")["show_grid"] != show_grid_before, "Grid command toggles map_info.show_grid")
            grid_after = next(command for command in h.call_json("command_list", {"filter": "32796"})["commands"] if command["id"] == 32796)
            check(grid_after["checked"] != grid_command["checked"], "Grid command checked state toggles with document state")
        finally:
            if h.call_json("map_info")["show_grid"] != show_grid_before:
                h.call("command_run", {"id": 32796})
        grid_restored = next(command for command in h.call_json("command_list", {"filter": "32796"})["commands"] if command["id"] == 32796)
        check(h.call_json("map_info")["show_grid"] == show_grid_before and grid_restored["checked"] == grid_command["checked"], "Grid visibility and checked state are restored")

        inserted = h.call_json("vmf_insert", {"vmf": box_vmf() + point_vmf(), "keep_ids": True})
        check(set(inserted["ids"]) == {101, 102}, "native solid and point entity inserted with unused ids preserved")
        solid_id, entity_id = 101, 102
        check(set(h.call_json("selection_get")["ids"]) == {solid_id, entity_id}, "insert selects both new roots by default")
        solid = get(h, solid_id)
        entity = get(h, entity_id)
        check(bounds_are(solid, [0, 0, 0], [64, 32, 16]), "solid bounds match inserted planes")
        check(len(solid["faces"]) == 6 and {face["id"] for face in solid["faces"]} == set(range(201, 207)), "six native faces preserve unused face ids")
        for face in solid["faces"]:
            check(face["solid"] == solid_id and len(face["points"]) == 4, "face owner id and polygon winding returned")
            check(len(face["normal"]) == 3 and face["normal"] == face["plane"]["normal"], "face normal is an xyz array and matches plane normal")
            check(abs(sum(value * value for value in face["normal"]) - 1) < 1e-4, "face plane normal is unit length")
            check(all(abs(sum(n * p for n, p in zip(face["normal"], point)) - face["plane"]["distance"]) < 1e-3 for point in face["points"]), "every polygon point lies on the returned plane")
            check(face["material"].lower() == MATERIAL and len(face["uaxis"]) == len(face["vaxis"]) == 4, "native face material and axes include texture shifts")
            check(face["scale"] == [0.25, 0.25] and face["rotation"] == 0 and face["lightmap_scale"] == 16 and face["smoothing_groups"] == 0 and not face["displacement"], "all native texture/detail attributes read back")
        check(entity["classname"] == "light" and entity["name"] == "Core_Test_Light" and entity["keys"]["_light"] == "255 200 100 400", "entity classname, targetname and keyvalues read back")
        check(entity["point"] and near(entity["origin"], [128, 32, 32]) and all(entity["bounds"]["mins"][i] <= entity["origin"][i] <= entity["bounds"]["maxs"][i] for i in range(3)), "point entity origin and enclosing bounds read back")
        check("faces" not in get(h, solid_id, "summary") and "keys" not in get(h, entity_id, "summary"), "summary detail excludes full geometry and entity keys")

        # Native entity_set keeps a CMapWorld history snapshot, not just the keys.
        # Undoing/redoing it must not corrupt that snapshot or replace the scene.
        scene_before_world_edit = snapshot(h, [solid_id, entity_id])
        stored_world = world_keys(h)
        if "message" in stored_world:
            h.call("entity_set", {"id": info["world_id"], "remove_keys": ["message"]})
        world_before = world_keys(h)
        check("message" not in world_before, "world history regression starts with an absent message key")
        new_sky = "sky_day01_02" if world_before.get("skyname") == "sky_day01_01" else "sky_day01_01"
        world_after = {**world_before, "skyname": new_sky, "message": "Core world history regression"}
        changed_world = h.call_json("entity_set", {"id": info["world_id"], "keyvalues": {"skyname": new_sky, "message": world_after["message"]}})
        check(changed_world["classname"] == "worldspawn" and world_keys(h) == world_after, "world entity_set changes skyname/message while preserving every other stored key")
        check(set(list_ids(h)) == {solid_id, entity_id} and approximately_equal(scene_before_world_edit, snapshot(h, [solid_id, entity_id])), "world key editing leaves the original solid and entity unchanged")
        h.call("undo")
        undone_world = world_keys(h)
        check(undone_world == world_before and "message" not in undone_world, "world undo restores all prior keys and removes the previously absent message")
        check(set(list_ids(h)) == {solid_id, entity_id} and approximately_equal(scene_before_world_edit, snapshot(h, [solid_id, entity_id])), "world undo preserves original scene ids, geometry and entity keys")
        h.call("redo")
        check(world_keys(h) == world_after, "world redo restores skyname/message and every unchanged key")
        check(set(list_ids(h)) == {solid_id, entity_id} and approximately_equal(scene_before_world_edit, snapshot(h, [solid_id, entity_id])), "world redo preserves original scene ids, geometry and entity keys")

        check(set(list_ids(h)) == {solid_id, entity_id}, "default list includes editable objects only")
        check(list_ids(h, kind="solid") == [solid_id], "kind filter")
        check(list_ids(h, classname="LIGHT") == [entity_id], "classname exact case-insensitive filter")
        check(list_ids(h, name="test_liGHT") == [entity_id], "targetname substring case-insensitive filter")
        check(list_ids(h, substring="mapsolid") == [solid_id], "generic substring matches Hammer class")
        check(list_ids(h, kind="solid", classname="light") == [], "filters combine with AND")
        inside = {"mins": [0, 0, 0], "maxs": [64, 32, 16]}
        touch = {"mins": [64, 8, 4], "maxs": [72, 24, 12]}
        check(list_ids(h, in_box=inside) == [solid_id], "in_box includes exact containment boundary")
        check(list_ids(h, kind="solid", touching_box=touch) == [solid_id], "touching_box includes boundary contact")
        check(list_ids(h, in_box=touch) == [], "in_box rejects partial overlap")
        page = h.call_json("objects_list", {"limit": 1, "offset": 1})
        check(page["total"] == 2 and len(page["objects"]) == 1 and ids(page) == list_ids(h)[1:2], "limit/offset paginate depth-first matches and retain total")
        check(h.call_json("objects_list", {"offset": 999})["objects"] == [], "offset beyond end returns an empty page")
        error(h, "objects_list", {"limit": 0}, "invalid pagination is rejected")
        error(h, "objects_list", {"in_box": {"mins": [1, 0, 0], "maxs": [0, 1, 1]}}, "inverted box is rejected")

        group = h.call_json("visgroup_create", {"name": "Core Filter", "ids": [solid_id]})
        check(list_ids(h, visgroup=group["id"]) == [solid_id] and list_ids(h, visgroup="core filter") == [solid_id], "visgroup filter accepts ids and case-insensitive names")
        h.call("visgroup_set_visible", {"visgroup": group["id"], "visible": False})
        check(solid_id in list_ids(h) and solid_id not in list_ids(h, visible_only=True), "hidden objects remain listed unless visible_only")
        check(not get(h, solid_id, "summary")["visible"], "object summary reports hidden visibility")
        h.call("visgroup_set_visible", {"visgroup": group["id"], "visible": True})
        check(solid_id in list_ids(h, visible_only=True), "visibility filter includes restored objects")

        h.call("selection_clear")
        check(h.call_json("selection_get")["ids"] == [] and h.call_json("selection_get")["bounds"] is None, "selection clear returns no objects/bounds")
        h.call("selection_set", {"ids": [solid_id]})
        check(list_ids(h, selected_only=True) == [solid_id], "selected_only filter")
        check(set(h.call_json("selection_set", {"ids": [entity_id], "mode": "add"})["ids"]) == {solid_id, entity_id}, "selection add")
        check(h.call_json("selection_set", {"ids": [solid_id], "mode": "remove"})["ids"] == [entity_id], "selection remove")
        check(h.call_json("selection_set", {"ids": [solid_id, entity_id], "mode": "toggle"})["ids"] == [solid_id], "selection toggle")
        error(h, "selection_set", {"ids": [entity_id, -1]}, "selection validates all ids before editing")
        check(h.call_json("selection_get")["ids"] == [solid_id], "invalid selection did not partially change state")
        check(h.call_json("select_where", {"box": inside, "kind": "solid"})["ids"] == [solid_id], "select_where containing box and top-level filter")
        check(h.call_json("select_where", {"box": touch, "touching": True, "filters": {"kind": "solid"}})["ids"] == [solid_id], "select_where touching box and nested filters")
        check(h.call_json("select_where", {"classname": "light"})["ids"] == [entity_id], "select_where entity filter")
        check(set(h.call_json("select_where", {"kind": "solid", "mode": "add"})["ids"]) == {solid_id, entity_id}, "select_where add mode")
        h.call("selection_set", {"ids": []})
        check(h.call_json("selection_get")["ids"] == [], "empty replacement ids clear selection")

        # Undo/redo geometry and per-call texture lock behavior use fresh id lookups after history.
        h.call("objects_transform", {"ids": [solid_id], "translate": [16, 24, 8], "texture_lock": True})
        moved = get(h, solid_id)
        check(bounds_are(moved, [16, 24, 8], [80, 56, 24]), "translation updates bounds")
        before_faces = {face["id"]: face for face in solid["faces"]}
        for face in moved["faces"]:
            point = before_faces[face["id"]]["points"][0]
            translated = [point[i] + [16, 24, 8][i] for i in range(3)]
            check(near(uv(before_faces[face["id"]], point), uv(face, translated)), "texture lock preserves translated point UV coordinates")
        h.call("undo")
        check(bounds_are(get(h, solid_id), [0, 0, 0], [64, 32, 16]), "undo restores geometry")
        h.call("redo")
        check(bounds_are(get(h, solid_id), [16, 24, 8], [80, 56, 24]), "redo reapplies geometry")
        h.call("undo")
        h.call("objects_transform", {"ids": [solid_id], "translate": [16, 0, 0], "texture_lock": False})
        check(all(near(face["uaxis"], before_faces[face["id"]]["uaxis"]) and near(face["vaxis"], before_faces[face["id"]]["vaxis"]) for face in get(h, solid_id)["faces"]), "texture lock false leaves world texture mapping unchanged on translation")
        h.call("undo")
        transforms = [
            ({"rotate": {"yaw": 90}}, [16, -16, 0], [48, 48, 16], "Euler yaw about default center"),
            ({"rotate": [90, 0, 0], "pivot": "origin"}, [0, 0, -64], [16, 32, 0], "pitch array about world origin"),
            ({"rotate": {"roll": 90}, "pivot": "origin"}, [0, -16, 0], [64, 0, 32], "Euler roll about world origin"),
            ({"axis": [0, 0, 2], "angle": 90, "pivot": "point", "point": [0, 0, 0]}, [-32, 0, 0], [0, 64, 16], "root axis-angle with explicit point"),
            ({"rotate": {"axis": [0, 0, 1], "angle": 90}, "pivot": [0, 0, 0]}, [-32, 0, 0], [0, 64, 16], "nested axis-angle with vector pivot"),
            ({"scale": [2, 0.5, 1.5]}, [-32, 8, -4], [96, 24, 20], "nonuniform scale about center"),
            ({"scale": 2, "rotate": {"yaw": 90}, "translate": [8, 4, 2], "pivot": "origin"}, [-56, 4, 2], [8, 132, 34], "scale then rotation then translation composition"),
        ]
        for arguments, mins, maxs, label in transforms:
            h.call("objects_transform", {"ids": [solid_id], **arguments})
            check(bounds_are(get(h, solid_id), mins, maxs), label)
            h.call("undo")
        h.call("selection_set", {"ids": [entity_id]})
        h.call("objects_transform", {"selection": True, "translate": [8, 16, 24]})
        check(near(get(h, entity_id)["origin"], [136, 48, 56]), "selection transform updates entity origin and keys")
        h.call("undo")
        error(h, "objects_transform", {"ids": [solid_id], "scale": 0}, "singular scale is rejected")
        error(h, "objects_transform", {"ids": [solid_id], "axis": [0, 0, 0], "angle": 90}, "zero axis is rejected")
        error(h, "objects_transform", {"ids": [solid_id], "selection": True, "translate": [1, 0, 0]}, "ambiguous ids/selection is rejected")

        exported = h.call_json("vmf_export", {"ids": [solid_id, entity_id]})
        check('"plane"' in exported["vmf"] and '"targetname"' in exported["vmf"], "VMF export contains real brush planes and entity keys")
        h.call("selection_set", {"ids": [solid_id]})
        check(h.call_json("vmf_export", {"selection": True})["ids"] == [solid_id], "VMF export selection source")
        check(set(h.call_json("vmf_export", {"all": True})["ids"]) == {solid_id, entity_id}, "VMF export all source")
        error(h, "vmf_export", {"ids": [solid_id], "all": True}, "VMF export rejects ambiguous sources")
        copied = h.call_json("objects_duplicate", {"ids": [solid_id, entity_id], "offset": [256, 0, 0]})
        copied_ids = copied["ids"]
        check(len(copied_ids) == 2 and set(copied_ids).isdisjoint({solid_id, entity_id}), "native duplication assigns fresh root ids")
        copies = h.call_json("object_get", {"ids": copied_ids, "detail": "full"})["objects"]
        copied_solid = next(obj for obj in copies if obj["kind"] == "solid")
        copied_entity = next(obj for obj in copies if obj["kind"] == "entity")
        check(bounds_are(copied_solid, [256, 0, 0], [320, 32, 16]) and near(copied_entity["origin"], [384, 32, 32]), "duplicate offset moves solid and entity")
        check(copied_entity["keys"]["_light"] == entity["keys"]["_light"] and all(face["material"].lower() == MATERIAL for face in copied_solid["faces"]), "duplication preserves native entity keys and face materials")
        check({face["id"] for face in copied_solid["faces"]}.isdisjoint(before_faces), "duplication assigns fresh face ids")
        check(set(h.call_json("selection_get")["ids"]) == set(copied_ids), "duplication selects copies")
        h.call("undo")
        check(set(list_ids(h)) == {solid_id, entity_id}, "one undo removes all duplicated roots")
        h.call("redo")
        check(set(copied_ids) <= set(list_ids(h)), "one redo restores all duplicated roots")
        deleted = h.call_json("objects_delete", {"ids": copied_ids})
        check(set(deleted["ids"]) == set(copied_ids) and deleted["deleted"] == 2, "objects_delete returns deleted root ids")
        check(set(list_ids(h)) == {solid_id, entity_id}, "delete removes copies from the map")
        h.call("undo")
        check(set(copied_ids) <= set(list_ids(h)), "undo restores deleted native objects")
        h.call("redo")
        check(set(list_ids(h)) == {solid_id, entity_id}, "redo deletes the restored objects")
        h.call("selection_set", {"ids": [solid_id]})
        copy = h.call_json("objects_duplicate", {"offset": [0, 128, 0]})["ids"][0]
        check(bounds_are(get(h, copy), [0, 128, 0], [64, 160, 16]), "duplicate defaults to selection")
        h.call("objects_delete", {"selection": True})
        check(copy not in list_ids(h), "delete can use the explicit selection source")

        selected = h.call_json("selection_get")["ids"]
        kept = h.call_json("vmf_insert", {"vmf": box_vmf(solid_id=9001, face_id=9101), "offset": [0, 256, 0], "keep_ids": True, "select": False})["ids"][0]
        check(kept == 9001 and bounds_are(get(h, kept), [0, 256, 0], [64, 288, 16]), "VMF keep_ids and offset are applied")
        check(h.call_json("selection_get")["ids"] == selected, "select false preserves selection")
        collision = h.call_json("vmf_insert", {"vmf": box_vmf(solid_id=9001, face_id=9101), "keep_ids": True, "select": False})["ids"][0]
        check(collision != kept and {face["id"] for face in get(h, collision)["faces"]}.isdisjoint({face["id"] for face in get(h, kept)["faces"]}), "keep_ids remaps colliding object and face ids")
        brush_text = 'entity\n{\n"id" "12001"\n"classname" "func_detail"\n' + box_vmf((0, 384, 0), (64, 416, 16), 12002, 12101) + '}\n'
        brush_entity = h.call_json("vmf_insert", {"vmf": brush_text, "select": False})["ids"][0]
        parented = h.call_json("vmf_insert", {"vmf": box_vmf((80, 384, 0), (144, 416, 16), 13001, 13101), "parent_id": brush_entity, "offset": [0, 0, 32], "select": False})["ids"][0]
        check(get(h, parented)["parent"] == brush_entity and not get(h, brush_entity)["point"] and bounds_are(get(h, parented), [80, 384, 32], [144, 416, 48]), "VMF insert applies offset and attaches solid to the requested brush entity")
        parent_copy = h.call_json("objects_duplicate", {"ids": [parented, brush_entity], "offset": [256, 0, 0]})["ids"]
        check(len(parent_copy) == 1 and len(list_ids(h, kind="solid")) == 7, "parent/child duplicate request copies parent once with both child solids")
        h.call("objects_delete", {"ids": parent_copy})
        map_group = h.call_json("group_create", {"ids": [kept, collision]})["id"]
        group_text = h.call_json("vmf_export", {"ids": [map_group, kept]})["vmf"]
        check(len(re.findall(r"\bsolid\s*\{", group_text)) == 2 and len(re.findall(r"\bgroup\s*\{", group_text)) == 1, "group export emits group metadata and both children exactly once")
        pasted_group = h.call_json("vmf_insert", {"vmf": group_text, "offset": [512, 0, 0], "select": False})["ids"]
        check(len(pasted_group) == 1 and get(h, pasted_group[0])["kind"] == "group", "native group fragment round-trip returns one group root")
        pasted_children = get(h, pasted_group[0])["children"]
        check(len(pasted_children) == 2 and all(get(h, child)["parent"] == pasted_group[0] for child in pasted_children), "group round-trip restores both parent-child links")
        h.call("undo")
        check(pasted_group[0] not in list_ids(h), "group insert is one undoable step")
        h.call("redo")
        check(len(get(h, pasted_group[0])["children"]) == 2, "group insert redo restores its hierarchy")
        h.call("objects_delete", {"ids": pasted_group})
        error(h, "vmf_insert", {"vmf": 'solid\n{\n"id" "7"'}, "malformed native VMF is rejected")
        error(h, "objects_delete", {"ids": [info["world_id"]]}, "deleting world is rejected")
        error(h, "object_get", {"ids": [-1]}, "invalid object id is rejected")

        # Save a real file, close it, load it through Hammer and compare native serialization and data.
        all_ids = list_ids(h, limit=10000)
        h.call("selection_clear")
        before = snapshot(h, all_ids)
        path = os.path.join(folder, "core_roundtrip.vmf")
        saved = h.call_json("map_save", {"path": path})
        check(os.path.isfile(path) and not saved["modified"] and os.path.normcase(saved["path"]) == os.path.normcase(path), "map_save writes a real VMF and clears modified state")
        expected_title = os.path.basename(path)
        check(saved["title"] == expected_title, "saved document title uses the real filename")
        h.call("objects_transform", {"ids": [solid_id], "translate": [1, 0, 0]})
        check(h.call_json("undo")["title"] == expected_title and h.call_json("redo")["title"] == expected_title,
              "saved document filename remains correct across undo and redo")
        h.call("undo")
        h.call("map_save")
        native_before = h.call_json("vmf_export", {"all": True})["vmf"]
        check(re.search(r'"classname"\s+"worldspawn"', native_before), "all-object export preserves worldspawn settings")
        with open(path, encoding="utf-8", errors="replace") as source:
            saved_text = source.read()
        check('"classname" "worldspawn"' in saved_text or re.search(r'"classname"\s+"worldspawn"', saved_text), "saved file includes worldspawn metadata")
        check(h.call_json("map_close")["closed"], "saved map closes without discard")
        check(h.call_json("hammer_status")["open_documents"] == 0, "status tracks no open documents after close")
        error(h, "objects_list", {}, "object tools reject calls with no active document")
        opened = h.call_json("map_open", {"path": path})
        check(os.path.normcase(opened["path"]) == os.path.normcase(path), "map_open activates saved file")
        check(set(list_ids(h, limit=10000)) == set(all_ids), "save/reopen preserves editable object ids")
        check(approximately_equal(before, snapshot(h, all_ids)), "save/reopen preserves bounds, face geometry/UVs/ids and entity keyvalues")
        native_after = h.call_json("vmf_export", {"all": True})["vmf"]
        if native_semantics(native_before) != native_semantics(native_after):
            print("\n".join(difflib.unified_diff(sorted(native_before.splitlines()), sorted(native_after.splitlines()), "before", "after", "", "", 0)))
        check(native_semantics(native_before) == native_semantics(native_after), "native VMF round-trips all geometry, ids, keyvalues and structure independent of native ordering/editor color")
        check(not h.call_json("map_save")["modified"], "map_save without path reuses the current file")
        saved_native = h.call_json("vmf_export", {"all": True})["vmf"]
        h.call("objects_transform", {"ids": [solid_id], "translate": [1, 0, 0]})
        error(h, "map_close", {}, "close refuses unsaved edits")
        check(h.call_json("map_info")["modified"], "refused close leaves the modified document active")
        check(h.call_json("map_close", {"discard_changes": True})["closed"], "discard_changes closes modified map without a dialog")
        check(h.call_json("hammer_status")["open_documents"] == 0, "final close removes the active document")
        check(isinstance(h.call_json("messages_get", {"limit": 20})["messages"], list), "captured Hammer messages remain queryable")

        # End the main client while the saved file's temporary directory is alive.
        # A new process must be able to open that file without any prior map_new.
        clients.close()
        with HammerMcp(exe=args.exe, headless=True, timeout=25) as first_open:
            opened_first = first_open.call_json("map_open", {"path": path})
            check(os.path.normcase(opened_first["path"]) == os.path.normcase(path), "fresh process opens the saved file as its first map operation")
            check(set(list_ids(first_open, limit=10000)) == set(all_ids), "first-process map_open preserves every saved object id")
            check(approximately_equal(before, snapshot(first_open, all_ids)), "first-process map_open preserves solid geometry, face data and entity keys")
            check(native_semantics(first_open.call_json("vmf_export", {"all": True})["vmf"]) == native_semantics(saved_native), "first-process map_open preserves the saved native VMF semantics")
            check(first_open.call_json("hammer_status")["headless"], "first-process map_open regression runs headless")
            check(first_open.call_json("map_close")["closed"], "first-process map_open document closes cleanly")
    print(f"\nall {checks} core checks passed")


if __name__ == "__main__":
    main()
