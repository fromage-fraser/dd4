# Map delivery, release and recovery

DD4 runs from the area directory. The policy lives in `../map-pilot.conf`. Keep it, its backup and the private drawings out of the web tree and deployment inputs. Back up the player, vault and exploration files together with the policy, layouts and the exact world setting before a release. The normal release archives don't cover those saves.

## General release

The live setting is GENERAL. All 155 areas with rooms have drawings. Keep
`DD4_MAP_ALLOW_GENERAL=1` on the launcher. Check `mapcontrol status`,
`mapcontrol areas unavailable` and the boot log after each restart. The
roster only limits access in PILOT and AUTO. Use the restricted settings
below to rehearse an update privately. A new installation starts closed.

1. Save the current matched release. Check the prior receipt and boot log.
   Run the [world checks](../doc/area-layouts.md) against the new files.
2. Put a new private candidate in `area/layout-staging/<key>.map`. Keep the
   approved map in `area/layouts/`. Restart the test game, then check
   the key, generation, revision and fingerprint before using
   `mapcontrol publish <key> <revision>`. Keep deliberate exclusions in
   map-identities.txt. A wording change alone needs no publication.
3. Check the current game log for each approved revision. Check a known
   boundary both ways and a secret return from the correct side. Try an
   empty profile and a returning one. A player should switch from the
   shared map once. Check the same character after reconnecting.
4. Take a fresh matched backup after publication. Verify the public GUI
   package has the Mud School starter only. Check the custom manifest and
   retired URLs for accidental map downloads.

## Private recovery sets

Run `server/scripts/map_release.py` as the game account. The backup command
takes the game root, a private directory (0700), the reviewed project ZIP,
the current boot log and the recorded full DD4 commit. Work outside the web
tree. The running installation keeps these sets under ~/dd4-map-releases.

```sh
python3 map_release.py backup "$HOME/dd4" "$sets" "$sets/projects.zip" "$log" "$commit"
python3 map_release.py restore "$sets/$archive" "$sets/rehearsal"
```

After checking the exports, put the pairs in private `projects/` and
`layouts/` directories under one folder. Run
`python3 map_release.py projects /private/review /private/projects.zip`.
It checks each saved publication stamp and refuses to overwrite a ZIP.
Verify the new ZIP in a rehearsal before replacing the operator's copy.

The private project ZIP has `projects/<key>.ddmap` and an `index.json`
object mapping each key to an ordered pair of SHA-256 strings for the
approved drawing and editable project. Make the pair only after reopening
the project in Builder and comparing the export at the published revision.
Keep the previous pair with its release. For a new drawing publish the
matching files to their permanent paths before taking the final backup.

Each archive includes the exact policy with its private roster, identities,
approved drawings, projects, revisions and checksums. The command rehearses
a restore before keeping the latest three distinct sets. The restore target
must be new and inside a private directory. It never installs over the game.
The files exclude players, vaults and character exploration. Protect those
separately and keep the deployment archive for the matching code and areas.

If a drawing breaks, use `mapcontrol area <key> off` first. Restore the
approved bytes, restart and check the fingerprint before turning it on.
For a rollback rehearse the matching code, areas, identities and drawings
together. Compare the restored grants with current revocations before
installing any policy. Keep delivery off until the log, access list and
test character agree. Preserve the original world identity and player data.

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

Build with the normal Linux Makefile. With the local test suite installed, run `python3 server/tests/map_sync.py /private/pilots` and `python3 server/tests/routes.py /private/pilots`. An optional second directory containing all 155 drawings checks that the other 150 cannot be delivered. The test harnesses use synthetic characters and a temporary world.
