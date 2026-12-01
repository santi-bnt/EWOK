# Firmware NXP FRDM-KL25Z

Target PlatformIO: `frdm_kl25z`, MKL25Z128VLK4, Mbed 6.17. Build from the repository root:

```powershell
pio run -d firmware/kl25
```

The bundled PlatformIO Freescale Kinetis platform supports the FRDM-KL25Z and its on-board CMSIS-DAP/Mbed bootloader. Use a Python version supported by the pinned Mbed build tools (Python 3.11 or earlier); Mbed 6.17's helper scripts import `imp` and `distutils`, removed in Python 3.12. The local Windows run used temporary, untracked compatibility modules to evaluate the build; these are not required or shipped by this firmware.

After `pio run` succeeds, flash only to a bare FRDM-KL25Z with every servo power lead disconnected. For the Mbed drag-and-drop bootloader, hold reset while reconnecting the board if needed, copy `firmware/kl25/.pio/build/frdm_kl25z/firmware.bin` to the mounted `BOOTLOADER` volume, and wait for the board to restart. Alternatively use `pio run -d firmware/kl25 -t upload` with a working CMSIS-DAP driver. Inspect the produced `firmware.elf`/map before reserving flash pages for persistent data. Never test with the servos attached until the calibration journal, persistent boot epoch, electrical supply, and physical motion envelope have all been reviewed.

## Board signal map

This allocation uses distinct timer channels and avoids the PTA0/SWD clock and PTA3/SWD data signals. Connector references are FRDM-KL25Z Rev. 2 quick-reference-card numbering. The pin mux/channel mapping is from the KL25Z target's Mbed `PeripheralPins.c`; header exposure was cross-checked against the NXP FRDM-KL25Z Rev. E schematic and quick reference card.

| Function | MCU signal / peripheral | Board connector |
|---|---|---|
| Leg servo 1 PWM | PTE29 / TPM0_CH2 | J10 pin 9 |
| Leg servo 2 PWM | PTE30 / TPM0_CH3 | J10 pin 11 |
| Leg servo 3 PWM | PTE31 / TPM0_CH4 | J2 pin 13 |
| Leg servo 4 PWM | PTD5 / TPM0_CH5 | J2 pin 4 |
| Head servo PWM | PTE21 / TPM1_CH1 | J10 pin 3 |
| UART TX / RX | PTE0 / PTE1, UART1 | J2 pins 18 / 20 |
| OLED I²C SCL / SDA | PTC10 / PTC11, I²C1 | J1 pins 13 / 15 |

The five PWM outputs are initialized with a 20 ms frame and zero duty (no servo command pulse). Do not feed servo V+ from the KL25Z or its I/O pins. Use a separate, appropriately sized servo supply, common logic/servo ground, and verify signal levels and power integrity with the actual boards before attachment. The OLED renderer is an optional SSD1306 implementation; only enable it after identifying the display controller and address.

## Safety boundary and remaining target work

At startup the firmware requests the v2 safety gate with boot epoch `0`, marks calibration invalid, and uses unset bounds. It therefore fails closed: remote ARM and all motion commands are rejected. This is deliberate. The durable flash boot-epoch journal, persistent per-joint calibration store, exact OLED controller/address selection, and verified electrical calibration are not implemented. Do not change `EWOK_KL25_BOOT_EPOCH` to a nonzero value or set calibration valid until a target-specific journal with power-loss recovery and wear-leveling has reserved flash outside the application image, been tested through resets/power cuts, and passed security review.

The KL25 SIM COP watchdog uses the LPO clock with COPT=3 (nominal 8192 ticks, about 8.2 s) and is serviced from the main loop. The timeout/reset behavior has not been measured or validated on a physical board. STOP/DISARM send no servo pulses, and no claim is made that zero duty is equivalent to removing actuator power. No physical flashing, servo motion, OLED rendering, brownout, or electrical test has been performed.