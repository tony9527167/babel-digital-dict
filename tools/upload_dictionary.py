#!/usr/bin/env python3
"""Upload a Compact v1 dictionary to the board's SD card over native USB."""

import argparse
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib
import pathlib

try:
  import serial
  from serial.tools import list_ports
except ImportError:
  sys.exit("Install pyserial first: python -m pip install pyserial")


def select_port(requested):
  if requested:
    return requested
  candidates = [port.device for port in list_ports.comports() if port.vid == 0x303A and port.pid == 0x1001]
  if len(candidates) != 1:
    raise ValueError("Specify --port; expected exactly one ESP32 USB Serial/JTAG device")
  return candidates[0]


def check_port_available(port):
  lsof = shutil.which("lsof")
  if sys.platform == "win32" or lsof is None:
    return

  paths = [port]
  if port.startswith("/dev/cu."):
    paths.append(port.replace("/dev/cu.", "/dev/tty.", 1))
  elif port.startswith("/dev/tty."):
    paths.append(port.replace("/dev/tty.", "/dev/cu.", 1))
  try:
    result = subprocess.run([lsof, "-Fpc", "--", *paths], capture_output=True, text=True, timeout=5)
  except subprocess.TimeoutExpired as error:
    raise RuntimeError(f"Timed out checking whether {port} is already in use") from error
  owners = [line[1:] for line in result.stdout.splitlines() if line.startswith("p")]
  if owners:
    raise RuntimeError(f"{port} is already open by PID {', '.join(owners)}. "
                       "Exit idf.py monitor with Ctrl+] and close other serial monitors, then retry.")


def reserve_port(connection):
  if sys.platform != "win32":
    import fcntl
    import termios

    # pyserial's exclusive flag uses flock; this also blocks other serial apps.
    fcntl.ioctl(connection.fileno(), termios.TIOCEXCL)


def response(connection, timeout=15):
  deadline = time.monotonic() + timeout
  line = bytearray()
  while time.monotonic() < deadline:
    byte = connection.read(1)
    if byte == b"\n":
      text = line.decode("ascii", errors="replace").strip()
      line.clear()
      if text.startswith("DDUSB "):
        message = text[6:]
        if message.startswith("ERROR "):
          raise RuntimeError(message[6:])
        return message
    elif byte:
      line.extend(byte)
      if len(line) > 1024:
        line.clear()
  raise TimeoutError("No upload response; check firmware, USB port, and serial monitor")


def expect(connection, expected):
  message = response(connection)
  if message != expected:
    raise RuntimeError(f"Expected {expected!r}, received {message!r}")


def upload(args):
  name = args.name or args.file.name
  if not re.fullmatch(r"[A-Za-z0-9_-]{1,31}\.dddc", name):
    raise ValueError("Filename must have 1-31 letters, digits, underscores or hyphens, then .dddc")

  with args.file.open("rb") as source:
    size = source.seek(0, 2)
    source.seek(0)
    header = source.read(40)
    if not 40 <= size <= 512 * 1024 * 1024:
      raise ValueError("File size must be between 40 bytes and 512 MiB")
    if header[:4] != b"DDDC" or struct.unpack_from("<II", header, 4) != (1, 0):
      raise ValueError("Expected an uncompressed Compact v1 .dddc dictionary")

    source.seek(0)
    checksum = 0
    while chunk := source.read(65536):
      checksum = zlib.crc32(chunk, checksum)
    source.seek(0)

    port = select_port(args.port)
    check_port_available(port)
    connection = serial.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=15, exclusive=True)
    # Set control lines before opening so opening the port does not reset the board.
    connection.dtr = False
    connection.rts = False
    connection.port = port
    with connection:
      reserve_port(connection)
      connection.reset_input_buffer()
      connection.write(f"\nDDUPLOAD {size} {checksum:08x} {name}\n".encode("ascii"))
      expect(connection, "READY 4096")
      print(f"Uploading {name} ({size:,} bytes) through {port}")
      started = time.monotonic()
      sent = 0
      next_progress = started
      while chunk := source.read(4096):
        if connection.write(chunk) != len(chunk):
          raise RuntimeError("Incomplete USB write")
        sent += len(chunk)
        expect(connection, f"ACK {sent}")
        now = time.monotonic()
        if now >= next_progress or sent == size:
          print(f"\r{sent / size:6.1%}  {sent:,}/{size:,} bytes", end="", flush=True)
          next_progress = now + 0.25
      expect(connection, "DONE rebooting")
      elapsed = time.monotonic() - started
      print(f"\nUploaded in {elapsed:.1f}s ({size / max(elapsed, 0.001) / 1024:.0f} KiB/s). Board restarting.")


def main():
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument("file", type=pathlib.Path, help="uncompressed Compact v1 .dddc file")
  parser.add_argument("--port", help="serial device; automatically detected for a single connected board")
  parser.add_argument("--name", help="destination filename, replacing any existing dictionary with that name")
  args = parser.parse_args()
  try:
    upload(args)
  except serial.SerialException as error:
    parser.exit(
        1,
        f"\nUpload failed: {error}\n"
        "Hint: another serial monitor may be using this port. "
        "Exit idf.py monitor with Ctrl+] and close VS Code serial monitors, then retry. "
        "If none are open, check the USB connection.\n",
    )
  except (OSError, ValueError, RuntimeError) as error:
    parser.exit(1, f"\nUpload failed: {error}\n")
  except KeyboardInterrupt:
    parser.exit(130, "\nUpload cancelled. Wait 10 seconds before retrying.\n")


if __name__ == "__main__":
  main()
