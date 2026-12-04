from pathlib import Path

Import("env")

project_dir = Path(env.subst("$PROJECT_DIR"))
build_dir = Path(env.subst("$BUILD_DIR"))

sd_root = project_dir / "third_party" / "pico-fatfs-sd"
sd_src = sd_root / "src"
fatfs_src = sd_root / "lib" / "fatfs" / "source"

# Include directories required by pico-fatfs-sd
env.Append(CPPPATH=[
    str(sd_src / "include"),
    str(sd_src / "sd_driver"),
    str(fatfs_src),
])

# Generate the PIO header required by the SDIO source files.
pio_file = sd_src / "sd_driver" / "SDIO" / "rp2040_sdio.pio"
pio_header = pio_file.with_suffix(".pio.h")

pioasm = (
    Path.home()
    / ".platformio"
    / "packages"
    / "tool-pioasm-norandomtechie"
    / "pioasm.exe"
)

if not pioasm.exists():
    raise RuntimeError(f"PIO assembler not found: {pioasm}")

if not pio_header.exists() or pio_file.stat().st_mtime > pio_header.stat().st_mtime:
    command = f'"{pioasm}" -o c-sdk "{pio_file}" "{pio_header}"'
    result = env.Execute(command)
    if result != 0:
        raise RuntimeError("Failed to generate the SD library PIO header")

# Compile the SD library sources.
sd_nodes = env.BuildSources(
    str(build_dir / "pico-fatfs-sd"),
    str(sd_src)
)

# Compile FatFs core files only.
# Do not compile diskio.c: this is a generic example skeleton.
fatfs_nodes = []
for filename in ["ff.c", "ffsystem.c", "ffunicode.c"]:
    fatfs_nodes += env.Object(
        str(build_dir / "pico-fatfs-fatfs" / (filename + ".o")),
        str(fatfs_src / filename)
    )
# Add FatFs object files to the final firmware link.
env.Append(PIOBUILDFILES=fatfs_nodes)
# Ensure the PIO header exists before compiling SDIO sources.
env.Depends(sd_nodes, str(pio_header))
