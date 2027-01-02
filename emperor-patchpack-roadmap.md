Ideas for Emperor-Patchpack

Diagonal Roads
- GRF flag support (needs revision)
- Draggable roads (done)
- Pathfinder adjustment (done)
- make diagonal roads half tile (not sure if doable?)
- road and rail share tile? (probably not doable)
- Make overtaking work on diagonals

Default setting tweaks (done)
- Wallclock timekeeping
- Cargodist
- Realistic braking
- Realistic braking allow modifying
- Equal delivery
- Polyline off
- drive through depots
- non-stop orders only

Remove non-non-stop orders (set "only allow non-stop orders" to default. "Go non-stop to" becomes "Go to" if setting is enabled.)

Station cargo behaviour stuff
- Instantly delete cargo from a station
- Trigger cargo to appear without a vehicle
- Cargo only appears once cargodist has found a destination
- Option to make orders "refit to available" by default


There is a new button in the station window "supplied cargo types". This opens a window similar to load by cargo type orders.

The dropdown next to each cargo type has 4 options:
- Supply if triggered (default behaviour)
- Do not supply (cargo type will never appear at this station. Any already waiting there is instatnly deleted.)
- Supply if destination found (cargo type will only appear once cargodist detects a valid destination. Cargo going "to any station" is instantly deleted.)
- Always supply (cargo type will always appear regardless if a vehicle has visited or not)



Group company colour stuff

In the colour scheme window, selecting a specific group puts the window into a mode that edits only the selected group. The window title changes from <company name> - colour scheme to <group name> - colour scheme. From there you can select the appropriate vehicle type and set individual colour schemes per vehicle type per the selected group.

For example, if you select a group that contains trains, then the truck, ship and plane buttons will be greyed out because it's a train group. Then you can click the train button and select a different livery for engine and wagon types, and the liveries only affect the currently selected group. Sub-groups inherit the liveries of the parent group.

Clicking the first button with the company manager face returns the interface to the standard mode affecting the whole company.



More Company colour stuff
- Add some more standard company colours, taken from NewCC TODO assemble palette mappings
- Add custom CC option with RGB hex code, hue, saturation, lightness and contrast sliders
- Save custom company colours in local config file



Add setting:
<<<<<<< Updated upstream
- Group colour cycles a la tpf2
<<<<<<< Updated upstream
Each new vehicle group, instead of inheriting the global company colour, selects the next permutation of 2 company colours, starting from the beginning. 1st cc cycles first, then 2nd cc cycles when 1st rolls back around.
=======
Each new vehicle group, instead of inheriting the global company colour, selects the next permutation of 2 company colours. 1st cc cycles first, then 2nd cc cycles when 1st rolls back around.
=======
- Group colour cycles a la tpf2 (done)
Each new vehicle group, instead of inheriting the global company colour, selects the next permutation of 2 company colours, starting from the beginning. 1st cc cycles first, then 2nd cc cycles when 1st rolls back around.
>>>>>>> Stashed changes
>>>>>>> Stashed changes
eg:
group 0: dark blue, dark blue
group 1: pale green, dark blue
..
group 15: white, dark blue
group 16: dark blue, pale green
group 17: pale green, pale green



Add things from citymania
- industry preview highlight
- copy paste?
