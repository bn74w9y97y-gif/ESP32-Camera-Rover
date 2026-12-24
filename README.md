# ESP32 Camera Rover

A two-wheel rover with a live camera and a handheld joystick remote. One ESP32 runs the camera and motors. A second ESP32 displays the video and sends steering and throttle commands over the rover’s own Wi-Fi network.

<p align="center">
  <img src="Models/Front.png" width="47%" alt="Rover from the front with the camera opening and orange skid">
  <img src="Models/Rear.png" width="47%" alt="Rear view showing the orange Race tail and charging opening">
</p>

The cylindrical body rides between two 106 mm wheels. During testing, sudden stops pitched the camera toward the floor. The shorter **Mini21 B Race tail** sets the nose-up angle, and the **Mini15 front skid** is glued below the camera to catch the body as it tips forward.

[Build guide](Documentation/Mini_Rover_Guide.pdf) · [Wiring diagrams](Documentation/Mini_Rover_Wiring.pdf) · [Parts list](Documentation/Components.csv) · [Printable models](Models/Print) · [Firmware](Firmware)

## How it works

| Rover | Handheld remote |
| --- | --- |
| ESP32-U with an OV2640 camera | ESP32-U with a 2.8-inch ILI9341 display |
| DRV8833 driver and two N20 gear motors | Two-axis analog joystick |
| Sends 160 × 120 JPEG frames over HTTP | Enlarges the frames to 320 × 240 and draws the joystick position |
| Mixes steering and throttle to drive the wheels independently | Sends a UDP control packet about every 40 ms |
| Single-cell battery and PowerBoost 1000C | USB power from a Mac or power bank |
| [TwoWheelRover.ino](Firmware/TwoWheelRover/TwoWheelRover.ino) | [HandheldDrive.ino](Firmware/HandheldDrive/HandheldDrive.ino) |

The remote flags stale video after 600 ms without a decoded frame. The rover cuts motor drive on that flag or after 300 ms without a valid command. The wheels coast when drive drops to zero. Center the stick with video restored to arm the motors again.

## Wiring

[Power and switch](Documentation/01_Rover_Power.png) · [Camera](Documentation/02_Rover_Camera.png) · [Motor driver](Documentation/03_Rover_Motors.png) · [Remote](Documentation/04_Remote.png) · [Pin table](Documentation/Wiring.csv)

Disconnect USB and battery power before wiring. Check the camera supply, the carrier jumper and the display regulator before applying power. The motor driver diagram includes both views of the board.

**Battery check** — Verify the plug polarity with a meter. Use a protected single-cell pack rated for the rover’s load and the PowerBoost’s 1 A charge current. The pictured salvaged pack’s protection and ratings are unverified. See the [PowerBoost guide](https://learn.adafruit.com/adafruit-powerboost-1000c-load-share-usb-charge-boost/overview) and [battery protection notes](https://learn.adafruit.com/li-ion-and-lipoly-batteries/protection-circuitry).

## Printing and assembly

The Mini14 chassis was printed in white PLA on a Bambu Lab A1 mini. Use [the print checklist](Documentation/Print_list.csv) for dimensions and quantities. Print the [D-shaft wheel](Models/Print/05_D3_Wheel_print_twice.stl) twice and the other eight files once each. Keep the scale at 100% in millimeters.

- Start with a 0.4 mm nozzle, 0.20 mm layers, three walls and 15% gyroid infill. Use four walls for the tail.
- Check the [openings](Models/Fit_guide.png) and [cap stops](Models/Mini14_Cap_Stops.png) before closing the body.
- Download [the interactive model](Models/Mini_Rover_3D.html) and open the file in a browser. Use **See inside** or drag the slider to separate the pieces. The [assembly STL](Models/VIEW_ONLY_Race_Assembly.stl) is for viewing only.
- The model shows the printed parts. The skid position is approximate. Dry-fit it before gluing. [Alternative tails](Models/Options) are included for comparison.

## Running the Arduino sketches

1. Install the ESP32 board package by Espressif Systems, version 3.x, in Arduino IDE. Choose **ESP32 Dev Module** for both classic ESP32 boards.
2. For the handheld, install **Adafruit GFX Library**, **Adafruit ILI9341**, **Adafruit BusIO** and **TJpg_Decoder**, including their dependencies.
3. Copy [RoverSecrets.example.h](Firmware/RoverSecrets.example.h) into both [TwoWheelRover](Firmware/TwoWheelRover) and [HandheldDrive](Firmware/HandheldDrive). Name each copy `RoverSecrets.h`. Set `PASS` to the same private password of 8–63 ASCII characters in each copy. This is for the rover’s network. Leave the example blank and keep the completed files off GitHub.
4. Disconnect the motor supply, battery and boost output. Open each sketch in Arduino IDE, select its board and port, and upload over USB. Unplug the rover’s USB cable before restoring its supply.
5. Lift both wheels. Start the rover, then power the handheld with the joystick centered. Wait for video and **LINK OK**. Test low throttle, both turns and stopping before driving on the floor.

The repository copy moves the Wi-Fi settings into local headers. The control logic passed [simulated tests](Documentation/Checks.txt). The simulation does not cover actual hardware, radio range or printed fit.
