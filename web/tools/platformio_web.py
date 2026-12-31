"""PlatformIO pre-script. Use the same generator as Arduino CLI."""
Import("env")
from pathlib import Path
import runpy

root = Path(env.subst("$PROJECT_DIR"))
dest = root / "generated"
flags = env.ParseFlags(env.get("BUILD_FLAGS", []))
if any(isinstance(d, (tuple, list)) and list(map(str, d)) == ["ENABLE_WEB_FRONTEND", "1"]
       for d in flags.get("CPPDEFINES", [])):
    runpy.run_path(str(root.parent / "web/tools/build_web.py"))["build"](dest)
    env.Append(CPPPATH=[str(dest)])
    env.BuildSources("$BUILD_DIR/web", str(dest), src_filter=["+<WebAssets.cpp>"])
