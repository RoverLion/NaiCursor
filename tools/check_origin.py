"""Check the passive TailCursor project ID without executing the supplied file."""
import argparse
from pathlib import Path
import uuid

PROJECT = "https://github.com/RoverLion/TailCursor"
PROJECT_ID = uuid.uuid5(uuid.NAMESPACE_URL, PROJECT)


def contains_id(path):
    # Allow a match to span blocks without loading an entire binary into memory.
    needle = PROJECT_ID.bytes
    tail = b""
    with path.open("rb") as stream:
        while block := stream.read(65536):
            data = tail + block
            if needle in data:
                return True
            tail = data[1-len(needle):]
    return False


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="离线检查 RoverLion 的项目标记，不能据此判断文件真伪。")
    parser.add_argument("file", type=Path, help="主程序 TailCursor.exe、TailCursor.app 或解包后的二进制文件")
    path = parser.parse_args().file
    if path.is_dir() and path.suffix.lower() == ".app":
        path = path / "Contents/MacOS/TailCursor"
    try:
        found = contains_id(path)
    except OSError as error:
        parser.error(str(error))
    print("发现项目标记" if found else "未发现项目标记", PROJECT, PROJECT_ID)
    raise SystemExit(0 if found else 1)
