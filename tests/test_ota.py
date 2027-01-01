"""Run the production guard and upload logic against simulated SDK/flash boundaries."""
import re
import subprocess
import unittest
from test_http_auth import ROOT, native_toolchain


class OtaTests(unittest.TestCase):
    def test_gif_decoder(self):
        build = ROOT / ".pio/host-ota-tests"
        build.mkdir(parents=True, exist_ok=True)
        source = (ROOT / "src/ui/ResourceImage.h").read_text()
        (build / "image.inc").write_text(source[source.index("struct LittleFile"):])
        self.compile_run("decoder")

    def test_preview_lifetime(self):
        build = ROOT / ".pio/host-ota-tests"
        build.mkdir(parents=True, exist_ok=True)
        source = (ROOT / "src/network/pages/StaticFileContentGet.h").read_text()
        handler = source.split('httpd_resp_set_type(req, "image/gif");')[1].split("\n  }")[0]
        (build / "preview.inc").write_text(handler)
        self.compile_run("preview")

    def test_preserve_theme_on_interrupted_transfer(self):
        self.assertTrue((ROOT / "src/network/ThemeUpload.h").exists(),
                        "theme upload still truncates the live file before receipt")
        self.compile_run("theme")

    def test_trial_and_transport(self):
        src = ROOT / "src"
        impl = src / "ota/OtaGuard.cpp"
        self.assertTrue(impl.exists(), "Arduino still acknowledges the image before setup")
        build = ROOT / ".pio/host-ota-tests"
        build.mkdir(parents=True, exist_ok=True)
        body = re.sub(r"^#include <(?:esp|freertos/|nvs_flash)[^\n]+", "", impl.read_text(), flags=re.M)
        (build / "guard.inc").write_text(body)
        self.compile_run("ota")

    def compile_run(self, name):
        src = ROOT / "src"
        build = ROOT / ".pio/host-ota-tests"
        build.mkdir(parents=True, exist_ok=True)
        compiler, includes, libs = native_toolchain()
        exe = build / f"{name}.exe"
        cmd = [str(compiler), "/nologo", "/EHsc", "/std:c++17", "/MD", "/utf-8",
               *[f"/I{p}" for p in includes], f"/I{src}", f"/I{src / 'ota'}", f"/I{build}",
               str(ROOT / f"tests/{name}.cpp"), f"/Fe:{exe}", "/link", *[f"/LIBPATH:{p}" for p in libs]]
        result = subprocess.run(cmd, cwd=build, capture_output=True, text=True, errors="replace")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = subprocess.run([str(exe)], cwd=ROOT, capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        print(result.stdout.strip())

    def test_reject_incomplete_before_switching_slots(self):
        self.compile_run("upload")
