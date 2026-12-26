# Test flights

One board, stock Aquila20 frame, motors and propellers, 2S LiHV packs, BetaFPV P1 air unit with VR04 goggles,
LiteRadio ELRS. Firmware: `firmware/aquila20_betaflight_2026.12.2_poc.bin`, settings: `cli/aquila20_settings.txt`,
Betaflight's default PIDs and filters.

## Indoors

- 16 blackbox logs, about 2.7 minutes armed in total, the longest 31 s. Hovering and gentle flying in a flat.
- Hover is clean in the logs, gyro noise is well filtered with the default filters (no RPM filter on this port).
- Battery sag under load down to 5.8-6.2 V on a 2S pack.
- Turtle mode was tried on carpet and did not flip the drone over; motor commands were right, the carpet was probably the problem.
- The OSD flight statistics showed 0 mAh and 0 A: there is no current sensor. A virtual current meter was set afterwards.

## Outdoors

- A fresh LiHV pack was detected as 3S and the OSD said "LAND NOW" on the ground. Fixed with `force_battery_cell_count = 2`
  and `vbat_max_cell_voltage = 440` (see [LESSONS.md](LESSONS.md)).
- After that the drone flew well outdoors, including aggressive flying, flips and rolls.
- The drone was then [lost in a field](memorial.svg): the video dropped, it was disarmed without video and not found. The cause of the video loss is
  not known and there is no log or DVR recording of that flight, so nothing can be said about the firmware's part in it, if any.

## Not tested

Long flights, flight on a battery to cut-off, turtle on a hard surface, failsafe in the air,
GPS rescue (there is no GPS), temperature.
