# Compare executable PE sections in a local smoke-test child before and after plugin activity.
# Only the launcher's own Popen handle is used. Paths alone cannot distinguish two loads of a DLL.
import ctypes as c
from ctypes import wintypes as w
from hashlib import sha256
from pathlib import Path
import struct


kernel = c.WinDLL('kernel32', use_last_error=True)


def snapshot(child):
	process = w.HANDLE(int(child._handle))
	modules = (w.HMODULE * 1024)()
	size = w.DWORD()
	if not kernel.K32EnumProcessModules(process, modules, c.sizeof(modules), c.byref(size)):
		raise c.WinError(c.get_last_error())
	if size.value > c.sizeof(modules):
		raise RuntimeError('Truncated module list')

	def read(address, count):
		data = c.create_string_buffer(count)
		if not kernel.ReadProcessMemory(process, c.c_void_p(address), data, c.c_size_t(count), None):
			raise c.WinError(c.get_last_error())
		return data

	result = {}
	for base in modules[:size.value // c.sizeof(w.HMODULE)]:
		name = c.create_unicode_buffer(32768)
		if not kernel.K32GetModuleFileNameExW(process, w.HMODULE(base), name, len(name)):
			raise c.WinError(c.get_last_error())
		pe = base + struct.unpack('<I', read(base + 60, 4))[0]
		magic, sections, optional = struct.unpack('<4s2xH12xH2x', read(pe, 24))
		if magic != b'PE\0\0':
			raise ValueError(name.value)
		for index in range(sections):
			header = read(pe + 24 + optional + index * 40, 40)
			length, rva, flags = struct.unpack('<8xII20xI', header)
			if flags & 0x20000000 and length:
				result[(name.value.lower(), base, index)] = sha256(read(base + rva, length)).hexdigest()
	return result


def compare(before, after, *, remote_client=False):
	common = before.keys() & after.keys()
	changed = [key for key in common if before[key] != after[key]]
	modules = {Path(key[0]).name for key in common}
	# A standalone client connected to srcds does not host the server's SourceMod modules.
	required = {'client.dll', 'engine.dll'} if remote_client else {
		'server.dll', 'sourcemod.left4slop2.dll', 'sourcemod.logic.dll', 'sourcepawn.vm.dll'}
	print(f'Executable sections: {len(common)} compared; {len(changed)} changed; '
		f'{len(before) - len(common)} gone; {len(after) - len(common)} new')
	for key in sorted(common):
		if Path(key[0]).name in required | {'engine.dll', 'engine_ds.dll'}:
			print(Path(key[0]).name, before[key], after[key])
	if changed or not required <= modules or not {'engine.dll', 'engine_ds.dll'} & modules:
		raise RuntimeError(f'Changed: {changed}, missing: {required - modules}')
