"""Make OpenQQScreenshot.exe: copy of QQScreenshot.exe whose Camera.dll import
points to OpenCa.dll (same length, so only the import-name bytes change)."""
import sys
import pefile

src, dst = sys.argv[1], sys.argv[2]
OLD, NEW = b"Camera.dll", b"OpenCa.dll"
assert len(OLD) == len(NEW)

pe = pefile.PE(src)
hits = [d for d in pe.DIRECTORY_ENTRY_IMPORT if d.dll.lower() == OLD.lower()]
if len(hits) != 1:
    sys.exit(f"expected exactly one {OLD!r} import descriptor, found {len(hits)}")
name_off = pe.get_offset_from_rva(hits[0].struct.Name)

data = bytearray(pe.__data__)
pe.close()
assert data[name_off:name_off + len(OLD)].lower() == OLD.lower()
data[name_off:name_off + len(NEW)] = NEW

# The Authenticode signature no longer matches; drop the security directory
# so the file is plainly unsigned instead of carrying a broken signature.
pe2 = pefile.PE(data=bytes(data))
pe2.OPTIONAL_HEADER.CheckSum = 0
sec =pe2.OPTIONAL_HEADER.DATA_DIRECTORY[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_SECURITY"]]
if sec.VirtualAddress:
    end = sec.VirtualAddress
    sec.VirtualAddress = 0
    sec.Size = 0
    out = bytearray(pe2.write())[:end]
else:
    out = pe2.write()

with open(dst, "wb") as f:
    f.write(out)
print(f"patched import {OLD.decode()} -> {NEW.decode()} at file offset 0x{name_off:x}; wrote {dst}")
