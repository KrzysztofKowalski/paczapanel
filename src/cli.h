#pragma once
// cli.h — command-line interface for paczapanel.
//
// C++23 port of the Python `debian-rgb` CLI. Subcommands:
//   display       Monitor OSD settings (DDC/CI + RealTek HID)
//   monitor-rgb   Monitor rear RGB LED (ITE 8595 / RGB Fusion 2.0)
//   case-rgb      Case/motherboard RGB (ASUS AURA)
//
// Exit codes: 0 on success, non-zero on error. Hardware/DDC failures
// throw std::exception; the caller (main) prints the message to stderr
// and returns a non-zero exit code.

namespace pacza {

// Run the command-line interface. Returns the process exit code.
int run_cli(int argc, char** argv);

}  // namespace pacza
