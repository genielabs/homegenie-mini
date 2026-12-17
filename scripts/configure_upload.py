"""Keep Arduino's OTA initializer out of NVS on factory-only ESP32 builds."""

from pathlib import Path
from runpy import run_path


def configure_upload(env):
    images = env.get("FLASH_EXTRA_IMAGES", [])
    if env.get("PIOPLATFORM") != "espressif32" or not images:
        return

    # Use the same CSV parser as the installed framework (including K/M sizes).
    tools = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32")) / "tools"
    parser = run_path(str(tools / "gen_esp32part.py"))
    csv = Path(env.subst("$PARTITIONS_TABLE_CSV"))
    table = parser["PartitionTable"].from_csv(csv.read_text(encoding="utf-8"))
    if any(table.find_by_type("data", "ota")):
        return

    for offset, image in images:
        path = Path(env.subst(image))
        if path.name != "boot_app0.bin":
            continue
        start = int(str(offset), 0)
        end = start + path.stat().st_size
        if not any(start < p.offset + p.size and end > p.offset
                   for p in table.find_by_type("data", "nvs")):
            continue

        # The platform has already expanded the images into esptool or OpenOCD flags.
        flags = list(env.get("UPLOADERFLAGS", []))
        for i in range(len(flags) - 1, 0, -1):
            if flags[i - 1] == offset and flags[i] == str(path):
                del flags[i - 1:i + 1]
            elif flags[i - 1] == "-c" and flags[i] == (
                    "program_esp {{%s}} %s verify" % (path.as_posix(), offset)):
                del flags[i - 1:i + 1]
        if any(path.name in str(flag) for flag in flags):
            raise RuntimeError("Cannot safely exclude boot_app0.bin from the NVS region")
        env.Replace(FLASH_EXTRA_IMAGES=[entry for entry in images if entry != (offset, image)],
                    UPLOADERFLAGS=flags)
        return


if "Import" in globals():
    Import("env")
    configure_upload(env)
