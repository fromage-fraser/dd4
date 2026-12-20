# Limited map pilot

DD4 runs from the area directory. The policy lives in `../map-pilot.conf`. Keep it, its backup and the private drawings out of the web tree and deployment inputs. Back up the player, vault and exploration files together with the policy, layouts and the exact world setting before a release. The normal release archives don't cover those saves.

## Starting and stopping

* No file means recording on, delivery off, no grants and no enabled drawings. A damaged or unreadable policy pauses both controls. Repair it offline and restart. Never load a backup automatically because it may reinstate revoked grants.
* Keep the file owned by the game account with mode 0600. DD4 validates and atomically replaces it. Staff use `mapcontrol status` to see the revision, saved grants, active count, drawing revisions, effective switches and errors. The roster holds up to 32 characters. The recorded name is for staff use. Access follows the saved ID.
* A nonempty `DD4_MAP_DELIVERY_OFF` value other than `0` closes delivery until a restart without that override. A failed policy save also forces delivery closed in memory. Resolve the disk error and verify the policy before restarting. Keep the override set if uncertain.
* Start with delivery off, ordinary recording on and all five approved revision 2 files privately installed. Preserve the effective `DD4_MAP_INSTANCE` across restarts. If it was unset, the fallback uses hostname, port and working directory. Never give a rehearsal copy the production instance.
* Enable school and midgaard separately. Allow a connected, normally saved test character and select pilot delivery. The player uses `ddmap pilot on` and then `ddmap pilot confirm`. Repeat for each additional tester. Enable gloomy, lemmings and abyss individually after checking the first route.
* To stop a drawing, use `mapcontrol area midgaard off`, substituting the correct key. Refreshing the sessions also drops pending transfers and stops walks. A replacement file needs a restart. Turn it back on only after verifying the revision and topology.
* Use `mapcontrol revoke <listed name>` for a single player or `mapcontrol delivery off` for everybody. Neither deletes history. `mapcontrol record off` is a separate emergency control. It attempts a checkpoint, retains dirty records for retry, and cannot reconstruct missed discoveries when restarted.
* Keep the ID-aware server in service during rollback. See [character identity recovery](map-recovery.md) if an older executable has already written a player file.

## Testing

Build with the normal Linux Makefile. Run `python3 server/tests/map_sync.py /private/pilots` and `python3 server/tests/routes.py /private/pilots`. An optional second directory containing all 155 drawings checks that the other 150 cannot be delivered. The test harnesses use synthetic characters and a temporary world.
