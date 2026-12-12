# Matched performance capture for the A/B runner. The caller owns the game, GPU lock, poses and settings.
# Requires xperf, psutil and perf_presents.cpp (build with /W4 /O2 and advapi32.lib via affinity.ps1).
# Launch with -dx12stats -dx12statsframes 200 -condebug. Enter presents() once per process, then call
# measure() at each settled pose. Run summarize() only after leaving presents() and checking tasklist again.
import collections
import contextlib
import csv
import ctypes
import json
import math
from pathlib import Path
import re
import statistics
import subprocess
import time

import psutil


CONTENDERS = re.compile(r'(left4slop2_win64|left4dead2|srcds.*|mod_l4d2_win64|msbuild|cl|link|shadercompil.*|'
                        r'dxc|spcomp|ambuild)\.exe', re.I)


def tasklist(path):
	data = subprocess.check_output(['tasklist', '/fo', 'csv', '/nh'])
	path.write_bytes(data)
	return [(name, pid) for name, pid, *_ in csv.reader(data.decode('latin1').splitlines())
	        if CONTENDERS.fullmatch(name)]


@contextlib.contextmanager
def presents(pid, directory, extractor):
	# DXGI-only session, not the global kernel logger. Never stop a session we didn't start.
	name = f'SourcePresents{pid}'
	trace = directory / 'presents.etl'
	subprocess.run(['xperf', '-start', name, '-on', 'Microsoft-Windows-DXGI:0xffffffffffffffff:5',
	                '-f', trace], check=True)
	try:
		yield
	finally:
		subprocess.run(['xperf', '-stop', name], check=True)
		with (directory / 'presents.csv').open('wb') as output:
			subprocess.run([extractor, str(pid), trace], stdout=output, check=True)
		trace.unlink()


def counter(function):
	value = ctypes.c_int64()
	function(ctypes.byref(value))
	return value.value


def snapshot(process):
	# QPC is the same clock as DXGI ETW. Thread times are scheduled CPU time, not elapsed Present stalls.
	qpc = counter(ctypes.windll.kernel32.QueryPerformanceCounter)
	return qpc, {t.id: 1000 * (t.user_time + t.system_time) for t in process.threads()}


def measure(game, path, repeats=2):
	process = psutil.Process(game.p.pid)
	frequency = counter(ctypes.windll.kernel32.QueryPerformanceFrequency)
	probes = ['getpos_exact', 'script printl(Director.GetCommonInfectedCount())', 'r_shadowmap_stats']
	game.send(['dx12_memreport'])
	# The render owner publishes the memory report asynchronously at the next Present.
	deadline = time.monotonic() + 15
	while 'DXGI LOCAL process memory: usage' not in game._read():
		if game.p.poll() is not None or time.monotonic() > deadline:
			raise TimeoutError('Missing DXGI memory report')
		time.sleep(.05)
	results = []
	for rep in range(repeats):
		# Collect counters outside the time interval. The first stats window may straddle the pose change.
		lead = game.send(probes)
		path.with_suffix(f'.{rep}.lead').write_bytes(lead.encode('latin1'))
		contenders = set()
		deadline = time.monotonic() + 90
		start = snapshot(process)
		while game._read().count('ShaderAPIDX12 GPU frame time:') < 4:
			if game.p.poll() is not None or time.monotonic() > deadline:
				raise TimeoutError('Missing DX12 timestamp windows')
			for p in psutil.process_iter(['name']):
				if p.pid != process.pid and CONTENDERS.fullmatch(p.info['name'] or ''):
					contenders.add((p.pid, p.info['name']))
			time.sleep(.2)
		stop = snapshot(process)
		log = game.send(probes)
		path.with_suffix(f'.{rep}.log').write_bytes(log.encode('latin1'))
		results.append(dict(start=start, stop=stop, busy=sorted(contenders), hz=frequency))
		path.with_suffix('.json').write_text(json.dumps(results))
		if contenders:
			raise RuntimeError(f'Contaminated series: {contenders}')


def gpu_metrics(text):
	# Nested timestamp scopes overlap. Do not sum them to infer total GPU time.
	windows = text.split('ShaderAPIDX12 stats/frame:')[2:5]
	metrics = collections.Counter()
	count = 0
	for window in windows:
		timing = re.search(r'GPU frame time: ([.\d]+) ms \((\d+) frames\)', window)
		if not timing or not re.search(r'available 1 completed \d+ skipped 0 overflow 0 invalid 0 scopeErrors 0', window):
			raise ValueError('Incomplete DX12 timestamp data')
		frames = int(timing[2])
		count += frames
		metrics['gpu'] += frames * float(timing[1])
		for event, ms in re.findall(r'GPU event (.*?): ([.\d]+) ms/frame', window):
			metrics['pass:' + event] += frames * float(ms)
		for label in ('draws', 'shadowDraws', 'submits', 'psoCreates', 'transient/frame', 'heapSwitches/frame'):
			match = re.search(r'\b' + label + r' ([.\d]+)', window)
			if match:
				metrics[label] += frames * float(match[1])
	if count < 600:
		raise ValueError(f'Only {count} GPU samples')
	return {key: value / count for key, value in metrics.items()}


def summarize(path, main_tid):
	with (path.parent / 'presents.csv').open() as f:
		events = [tuple(map(int, row)) for row in csv.reader(f)]
	lead = path.with_suffix('.0.lead').read_text(encoding='latin1')
	vram = re.findall(r'DXGI LOCAL process memory: usage (\d+) bytes', lead)
	if not vram:
		raise ValueError('Missing DXGI memory report')
	for rep, sample in enumerate(json.loads(path.with_suffix('.json').read_text())):
		start, before = sample['start']
		stop, after = sample['stop']
		selected = [event for event in events if start <= event[0] <= stop]
		if sample['busy'] or len(selected) < 601 or any(event[3] for event in selected):
			raise ValueError('Contaminated, incomplete or vsynced run')
		present_tid, = {event[1] for event in selected}
		ms = sorted((b[0] - a[0]) * 1000 / sample['hz'] for a, b in zip(selected, selected[1:]))
		cpu = {int(k): (v - before[k]) / len(selected) for k, v in after.items() if k in before}
		stats = {f'p{p}': ms[math.ceil(len(ms) * p / 100) - 1] for p in (50, 95, 99)}
		stats.update(n=len(ms), mean=statistics.mean(ms), cpu=cpu[main_tid], render=cpu[present_tid],
		             shared=main_tid == present_tid, vram=int(vram[-1]) / 1048576)
		stats.update(gpu_metrics(path.with_suffix(f'.{rep}.log').read_text(encoding='latin1')))
		yield stats
