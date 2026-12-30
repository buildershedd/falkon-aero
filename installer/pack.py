#!/usr/bin/env python3
"""Make the single file installer: wizard + payload + footer.

usage: pack.py WIZARD STAGE_DIR VERSION OUTPUT
STAGE_DIR holds what gets installed: bin/, lib/, share/.
"""
import io
import os
import shutil
import struct
import sys
import tarfile

MAGIC = b"FAEROPK1"


def main():
    wizard, stage, version, output = sys.argv[1:]
    payload = io.BytesIO()
    with tarfile.open(fileobj=payload, mode="w:gz") as tar:
        for name in sorted(os.listdir(stage)):
            tar.add(os.path.join(stage, name), arcname=name)
        marker = tarfile.TarInfo("falkon-aero.manifest")
        data = (version + "\n").encode()
        marker.size = len(data)
        tar.addfile(marker, io.BytesIO(data))

    with open(output, "wb") as out:
        with open(wizard, "rb") as f:
            shutil.copyfileobj(f, out)
        out.write(payload.getvalue())
        out.write(struct.pack("<Q", len(payload.getvalue())))
        out.write(MAGIC)
    os.chmod(output, 0o755)


if __name__ == "__main__":
    main()
