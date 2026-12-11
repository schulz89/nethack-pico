"""Report linker-defined flash and main SRAM usage for the native game."""
import argparse
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("elf")
args = parser.parse_args()
symbols = {}
for line in subprocess.check_output(["arm-none-eabi-nm", "--defined-only", args.elf],
                                    text=True).splitlines():
    address, _, name = line.split(maxsplit=2)
    symbols[name] = int(address, 16)

flash = symbols["__flash_binary_end"] - symbols["__flash_binary_start"]
static = symbols["__end__"] - 0x20000000
heap = symbols["__HeapLimit"] - symbols["__end__"]
stack = symbols["__StackTop"] - symbols["__StackBottom"]
if stack != 16 * 1024 or heap <= 0 or symbols["__HeapLimit"] != symbols["__StackBottom"]:
    raise SystemExit("Invalid heap or core-0 stack bounds")
print(f"Flash payload: {flash:,} B; main SRAM: {static:,} B static, "
      f"{stack:,} B stack, {heap:,} B heap")
