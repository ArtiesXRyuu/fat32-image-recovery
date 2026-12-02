"""Create sparse, deterministic, bounded FAT32 benchmark and limit fixtures."""
import ctypes
import os
import struct

from carving_fixtures import jpeg, png
from fixtures import boot_sector, fsinfo_sector
from recovery_fixtures import entry

def make_sparse(file):
    if os.name != "nt":
        return
    from ctypes import wintypes
    from msvcrt import get_osfhandle
    control = ctypes.WinDLL("kernel32", use_last_error=True).DeviceIoControl
    control.argtypes = (wintypes.HANDLE, wintypes.DWORD, wintypes.LPVOID, wintypes.DWORD,
                        wintypes.LPVOID, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD), wintypes.LPVOID)
    control.restype = wintypes.BOOL
    count = wintypes.DWORD()
    if not control(get_osfhandle(file.fileno()), 0x000900C4, None, 0, None, 0, ctypes.byref(count), None):
        raise ctypes.WinError(ctypes.get_last_error())


def fixture(path, clusters, payload):
    sectors = (clusters + 2 + 127) // 128
    data = (32 + 2 * sectors) * 512
    with path.open("w+b") as file:
        make_sparse(file)
        file.truncate(data + 512 * clusters)
        for sector in (0, 6):
            file.seek(512 * sector)
            file.write(boot_sector(fat_sectors=sectors, clusters=clusters))
            file.write(fsinfo_sector(512, 0xFFFFFFFF, 0xFFFFFFFF))
        for sector in (32, 32 + sectors):
            file.seek(512 * sector)
            file.write(struct.pack("<III", 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF))
        file.seek(data)
        file.write(entry(0, 100, len(payload)) + bytes(32))
        file.seek(data + 98 * 512)
        file.write(payload)
        file.seek(data + 32 * 512 + 511)
        file.write(jpeg(restart=True))
        file.seek(data + 64 * 512 + 511)
        file.write(png())
    return data, 512 * clusters
