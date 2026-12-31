"""Check the app manifest against the pinned standard NopenScript project CLI."""

import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from build import BUILD, COMPILER, ROOT, compile_source


def main():
    manifest = json.loads((ROOT / "nopen.project.json").read_text())
    expected = [f"build/{name}" for name in (BUILD / "topluyo-libraries.txt").read_text().splitlines()]
    assert set(manifest["dependencies"]) == set(expected) and len(manifest["dependencies"]) == len(expected)
    assert manifest["entry"] == "src/main.ns" and manifest["strict"]
    assert all((ROOT / dependency).is_file() for dependency in manifest["dependencies"])

    # Exercise the editor-compatible project metadata reader with a small
    # standard entry. The product's Vulkan document is compiled by build.py.
    with TemporaryDirectory(prefix="manifest-", dir=BUILD) as work:
        root = Path(work)
        for folder in ("src", "libs", "build", "assets"):
            (root / folder).mkdir()
        probe = root / "src/manifest-probe.ns"
        probe.write_text("Fiil oluştur manifest doğrula: { 1 tut. }\n")
        compile_source(probe, root / "build/manifest-probe.nbl",
                       "--module", "manifestprobe", "--export", "manifest doğrula")
        (root / manifest["entry"]).write_text("1 tut.\n")
        checked = {**manifest, "dependencies": ["build/manifest-probe.nbl"]}
        path = root / "nopen.project.json"
        path.write_text(json.dumps(checked))
        result = subprocess.run(["dotnet", COMPILER, "build", path, "--katı"], check=True, capture_output=True,
                                text=True)
        assert "E_USAGE" not in result.stderr
        assert Path(json.loads(result.stdout)["app"]).is_file()
    print("PASS NOPEN_PROJECT_MANIFEST_STANDARD_LANG_AND_DEPENDENCY_ARRAY")


if __name__ == "__main__":
    main()
