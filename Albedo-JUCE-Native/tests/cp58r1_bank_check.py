"""Compare final plugin resource 102 with the generated PCM24 bank."""
import hashlib
from pathlib import Path
import sys
import struct
import pefile

expected = Path(sys.argv[1]).read_bytes()
if expected.startswith(b"VTRB1\0\0\0"):
    # CP67 is an explicitly authorized substitute. Validate header, size,
    # content hash AND exact embedded PE resource bytes, not a flag alone.
    assert len(expected)==20+32*3*215760
    assert struct.unpack_from("<III",expected,8)==(32,96000,215760)
    assert hashlib.sha256(expected).hexdigest()=="10cb6a6d2d8237d12b03cc7fcbe451fb4c324792ad68393cdbf8a6ae784e6496"
else:
    # Keep legacy VTRB2 verification for older releases.
    assert expected.startswith(b"VTRB2\0\0\0")
for module in sys.argv[2:]:
    pe = pefile.PE(module)
    def child(directory, ident):
        return next(entry.directory for entry in directory.entries if entry.id == ident)
    languages = child(child(pe.DIRECTORY_ENTRY_RESOURCE, 10), 102).entries
    assert languages
    for lang in languages:
        leaf = lang.data.struct
        payload = pe.get_data(leaf.OffsetToData, leaf.Size)
        assert payload == expected, module
    print(module, len(expected), hashlib.sha256(expected).hexdigest())
