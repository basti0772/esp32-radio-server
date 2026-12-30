"""PlatformIO pre-script. Use the same generator as Arduino CLI."""
Import("env")
from pathlib import Path
import runpy

root = Path(env.subst("$PROJECT_DIR"))
dest = root / "generated"
runpy.run_path(str(root.parent / "web/tools/build_web.py"))["build"](dest)
env.Append(CPPPATH=[str(dest)])
env.BuildSources("$BUILD_DIR/web", str(dest), src_filter=["+<WebAssets.cpp>"])
