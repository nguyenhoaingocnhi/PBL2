"""Đóng gói mã nguồn TutorFlow cùng dữ liệu mô phỏng độc lập."""
from __future__ import annotations

import hashlib
import secrets
from pathlib import Path
from tempfile import NamedTemporaryFile
from xml.etree import ElementTree
from zipfile import ZIP_DEFLATED, ZipFile

from generate_demo import generate

ROOT = Path(__file__).resolve().parents[1]
PREFIX = "TutorFlow"
TARGET = ROOT / "dist" / "TutorFlow-demo.zip"


def demo_admin() -> str:
    # Định dạng của Sha256::hashPassword. Tài khoản công khai chỉ dành cho mô phỏng.
    salt = secrets.token_hex(16).encode("ascii")
    digest = hashlib.sha256(salt + b":PBL2demo").digest()
    for _ in range(5000):
        digest = hashlib.sha256(digest + salt).digest()
    return f"admin|{salt.decode('ascii')}|{digest.hex()}\n"


def source_files() -> list[Path]:
    names = {
        "CMakeLists.txt", "icons.qrc", "README.md", ".gitignore", ".gitattributes", "run_app.bat",
        "assets/lucide/LICENSE", "assets/styles/app.qss",
        "tools/check_data.py", "tools/check_ui_phase2.py",
        "tools/generate_demo.py", "tools/package_demo.py",
    }
    for folder in ("src", "tests"):
        for suffix in ("*.h", "*.cpp"):
            for path in (ROOT / folder).rglob(suffix):
                names.add(path.relative_to(ROOT).as_posix())
    for item in ElementTree.parse(ROOT / "icons.qrc").findall(".//file"):
        path = Path(item.text or "")
        if not path.parts or path.parts[0] != "assets" or ".." in path.parts:
            raise ValueError(f"Tài nguyên không hợp lệ {path}")
        names.add(path.as_posix())
    paths = [ROOT / name for name in sorted(names)]
    for path in paths:
        if not path.is_file() or path.resolve() != path:
            raise ValueError(f"Thiếu tệp hoặc đường dẫn không hợp lệ {path}")
    return paths


def package() -> Path:
    files = source_files()
    # Tạo mới trong bộ nhớ để không đọc tệp admin hoặc hồ sơ đang dùng.
    sample = generate()
    TARGET.parent.mkdir(exist_ok=True)
    with NamedTemporaryFile(dir=TARGET.parent, suffix=".tmp", delete=False) as temp:
        draft = Path(temp.name)
    try:
        with ZipFile(draft, "w", compression=ZIP_DEFLATED) as archive:
            for path in files:
                archive.write(path, f"{PREFIX}/{path.relative_to(ROOT).as_posix()}")
            for name in ("student.txt", "tutor.txt", "class.txt", "contracts.txt"):
                content = "\n".join(sample[name]) + "\n"
                archive.writestr(f"{PREFIX}/data/{name}", content)
                archive.writestr(f"{PREFIX}/data/demo/{name}", content)
            archive.writestr(f"{PREFIX}/data/admin.txt", demo_admin())
        with ZipFile(draft) as archive:
            if archive.testzip() is not None:
                raise ValueError("Không thể kiểm tra gói trình diễn.")
        draft.replace(TARGET)
    finally:
        draft.unlink(missing_ok=True)
    return TARGET


if __name__ == "__main__":
    print(package())
