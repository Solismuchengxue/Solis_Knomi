"""Run real Moonraker decoding, scene selection and progress logic with host hardware stubs."""
import re
import subprocess
import unittest

from test_http_auth import ROOT, native_toolchain


class PrintStatusTests(unittest.TestCase):
    def test_moonraker_to_display(self):
        compiler, includes, libs = native_toolchain()
        build = ROOT / ".pio/host-print-tests"
        build.mkdir(parents=True, exist_ok=True)
        src = ROOT / "src"
        # Join the actual implementations without hardware headers. The host provides only
        # ESP/transport, display primitives, image playback and configuration boundaries.
        headers = [src / "network/KlipperStreaming.h", src / "ui/SceneTimer.h",
                   src / "scenes/SceneDeps.h", src / "scenes/SwitchSceneRequest.h",
                   src / "scenes/AbstractScene.h", src / "scenes/BootupLogo.h",
                   *sorted(p for p in (src / "scenes").glob("*Scene.h") if p.name != "AbstractScene.h"),
                   src / "scenes/SwitchSceneRequest.cpp", src / "ui/SceneManager.h"]
        code = []
        for p in headers:
            body = re.sub(r'^#include (?!.*PrinterStatus\.h).*$', '', p.read_text(encoding="utf-8"), flags=re.M)
            code.append(body)
        (build / "scenes.inc").write_text("\n".join(code), encoding="utf-8")
        exe = build / "status.exe"
        cmd = [str(compiler), "/nologo", "/EHsc", "/std:c++17", "/MD", "/utf-8",
               *[f"/I{p}" for p in includes], f"/I{src}", f"/I{src / 'network'}", f"/I{build}",
               f"/I{ROOT / '.pio/libdeps/knomiv1-4mb/ArduinoJson/src'}", str(ROOT / "tests/print_status.cpp"),
               f"/Fe:{exe}", "/link", *[f"/LIBPATH:{p}" for p in libs]]
        result = subprocess.run(cmd, cwd=build, capture_output=True, text=True, errors="replace")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        print(result.stdout.strip())
