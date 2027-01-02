Ideas for Emperor-Patchpack

Diagonal Roads
- GRF flag support (needs revision)
- Draggable roads (done)
- Pathfinder adjustment (done)
- make diagonal roads half tile (not sure if doable?)
- road and rail share tile? (probably not doable)

Default setting tweaks
- Wallclock timekeeping
- Cargodist
- Realistic braking
- Realistic braking allow modifying
- Equal delivery
- Polyline off
- drive through depots
- Remove non-non-stop orders (set "only allow non-stop orders" to default. "Go non-stop to" becomes "Go to" if setting is enabled.)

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

Add to the colour scheme window:
- A dropdown which contains "global" followed by a list of all vehicle groups in the company, regrdless of vehicle type
- Remove the four per-group livery buttons
- when a group containing a vehicle type is selected, the buttons for other vehicle types are greyed out
- To the left of the colour dropdowns is a "randomise" button which selects 2 random company colours
- Each colour dropdown has a "custom" option followed by the fixed company colours


More Company colour stuff
- Add some more standard company colours, taken from NewCC
- Add custom CC option with RGB hex code, hue, saturation, lightness and contrast sliders
- Save custom company colours in local config file

Add setting:
- Group colour cycles a la tpf2
Each new vehicle group, instead of inheriting the global company colour, selects the next permutation of 2 company colours. 1st cc cycles first, then 2nd cc cycles when 1st rolls back around.
<<<<<<< Updated upstream
=======
=======
- Group colour cycles a la tpf2 (done)
Each new vehicle group, instead of inheriting the global company colour, selects the next permutation of 2 company colours, starting from the beginning. 1st cc cycles first, then 2nd cc cycles when 1st rolls back around.
>>>>>>> Stashed changes
eg:
group 0: dark blue, dark blue
group 1: pale green, dark blue
..
group 15: white, dark blue
group 16: pale green, dark blue
group 17: pale green, pale green



Add things from citymania
- industry preview highlight
- copy paste?
