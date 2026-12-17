"""Run with python test/upload/test.py after installing the Arduino ESP32 framework."""
import os
import struct
from pathlib import Path
from runpy import run_path
import unittest

ROOT = Path(__file__).resolve().parents[2]
CORE = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
FRAMEWORK = CORE / "packages/framework-arduinoespressif32"
BOOT = FRAMEWORK / "tools/partitions/boot_app0.bin"
FACTORY = ROOT / "src/partitions.csv"
OTA = FRAMEWORK / "tools/partitions/default_16MB.csv"
configure = run_path(str(ROOT / "scripts/configure_upload.py"))["configure_upload"]


class Upload(dict):
    def __init__(self, csv=FACTORY):
        images = [("0x0000", "bootloader.bin"), ("0x8000", "partitions.bin"),
                  ("0xe000", str(BOOT))]
        super().__init__(PIOPLATFORM="espressif32", FLASH_EXTRA_IMAGES=images,
                         UPLOADERFLAGS=["write_flash"] + [v for pair in images for v in pair])
        self.csv = csv

    def PioPlatform(self):
        return self

    def get_package_dir(self, name):
        return str(FRAMEWORK)

    def subst(self, value):
        return str(self.csv) if value == "$PARTITIONS_TABLE_CSV" else value

    Replace = dict.update


class UploadTest(unittest.TestCase):
    def test_c3_flash_regions(self):
        build = Path(os.environ.get("PLATFORMIO_BUILD_DIR", ROOT / ".pio/build")) / "color-light-c3"
        if not (build / "partitions.bin").is_file():
            self.skipTest("Build color-light-c3 first to check the actual flash regions")
        data = []
        app = None
        raw = (build / "partitions.bin").read_bytes()
        for magic, kind, subtype, offset, size, label in struct.iter_unpack("<HBBII16s4x", raw):
            if magic != 0x50AA:
                break
            if kind == 1:
                data.append((offset, offset + size, label.rstrip(b"\0")))
            elif kind == 0 and subtype == 0:
                app = offset
        self.assertIsNotNone(app)
        self.assertTrue(data)
        env = Upload()
        configure(env)
        for address, name in env["FLASH_EXTRA_IMAGES"] + [(hex(app), "firmware.bin")]:
            start = int(address, 0)
            # Flash erases whole 4 KiB sectors.
            end = (start + (build / name).stat().st_size + 4095) & ~4095
            for first, last, label in data:
                self.assertFalse(start < last and end > first, (name, label))

    def test_factory(self):
        env = Upload()
        configure(env)
        configure(env)
        self.assertEqual(env["UPLOADERFLAGS"],
                         ["write_flash", "0x0000", "bootloader.bin", "0x8000", "partitions.bin"])
        self.assertEqual(env["FLASH_EXTRA_IMAGES"], [("0x0000", "bootloader.bin"),
                                                    ("0x8000", "partitions.bin")])

    def test_openocd(self):
        env = Upload()
        flags = ["-c", "program_esp {{$SOURCE}} 0x10000 verify"]
        env["UPLOADERFLAGS"] = flags + ["-c", "program_esp {{%s}} 0xe000 verify" % BOOT.as_posix()]
        configure(env)
        self.assertEqual(env["UPLOADERFLAGS"], flags)

    def test_ota_and_esp8266(self):
        for env in (Upload(OTA), Upload()):
            if env.csv == FACTORY:
                env["PIOPLATFORM"] = "espressif8266"
            before = list(env["UPLOADERFLAGS"])
            configure(env)
            self.assertEqual(env["UPLOADERFLAGS"], before)
            self.assertIn(("0xe000", str(BOOT)), env["FLASH_EXTRA_IMAGES"])

    def test_unrecognized_upload_syntax_stops_build(self):
        env = Upload()
        env["UPLOADERFLAGS"] = ["0xe000:boot_app0.bin"]
        with self.assertRaises(RuntimeError):
            configure(env)


if __name__ == "__main__":
    unittest.main()
