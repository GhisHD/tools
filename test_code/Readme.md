# Raspberry Pi Test

This code is an example Compute Module test system designed to run on a Raspberry Pi.  The idea is that the
test code talks to the unit under test through the serial port on the Raspberry Pi (/dev/ttyAMA0), this requires
that the test master is not already running a getty (i.e. a login prompt) on the serial port.

## Removing the getty from the serial port

First edit /etc/inittab and remove the line near the end which spawns and getty on /dev/ttyAMA0

## Connect UUT to Raspberry Pi

Connect the Unit Under Test to the Raspberry Pi through the USB, then use the tools/usbboot to run a buildroot
fat image on the compute module.  See [usbboot](../usbboot/Readme.md)

```
$ sudo rpiboot -b fatimage -x ./test_code
```

What this will do is use the USB booting mechanism to boot the UUT and run the buildroot image.  When it has
finished the downloading it then runs the test_code.

## Building the test code

To build the test code just use make

```
$ make
```

## Running the local test fixture

Pass the unit's single-line login and password through the test harness
environment variables UUT_LOGIN and UUT_PASSWORD. Supply them to the child
process running test_code. The program fails before opening the serial port
if either is missing. Avoid printing the environment or checking secrets
into the repository.

Each serial prompt has a 100-second deadline and a 64 KiB output limit.
The harness sends a complete command line, handles optional command echo
and reports the result of each test. The sample expects one USB device.
An unsuccessful check returns a failing exit status after the interactive
session ends.

Run `make check` for local socket-based tests without a device or credentials.
