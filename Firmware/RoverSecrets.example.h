#pragma once
// Copy this template into each sketch folder as RoverSecrets.h.
// Choose the same private password on both boards. Keep the completed files off GitHub.
constexpr char SSID[] = "Rover-Camera";
constexpr char PASS[] = "";
static_assert(sizeof(PASS) >= 9 && sizeof(PASS) <= 64,
              "Set a password of 8 to 63 ASCII characters in RoverSecrets.h");
