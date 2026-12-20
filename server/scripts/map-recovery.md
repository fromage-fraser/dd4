# Keeping discoveries during a rollback

Use the current DD4 executable when withdrawing a drawing. Keep the instance ID and character files unchanged. An old executable that predates character maps can read a new character and silently discard its ID on the next save.

## If a pre-map executable has saved a character

1. Stop writers and prevent another login. Preserve the current player tree, vaults, backups, exploration directory and world settings together. Use a separate rehearsal copy. Find the matched checkpoint taken immediately before the downgrade.
2. Establish that both saves belong to the same character from the rollback record. A reused name is insufficient. Stop for a deleted or recreated character, a rename, a second ID, a damaged file, or an ownership doubt. Never combine histories automatically.
3. If the newer save lacks its ID, use the original ID recorded in the checkpoint and the matching world 1 exploration file. The utility expects uncompressed Linux pfiles in two different directories with the same basename. It writes a separate candidate with exclusive creation. It leaves every input untouched.

```sh
python3 server/scripts/recover_map_id.py \
  --checkpoint "$checkpoint_player" --current "$later_player" \
  --history "$original_map" --expected-id "$recorded_id" \
  --confirmed-same-character --output "$new_candidate"
```

4. Confirm that the only added line is the original `*CharId`. In the isolated copy, use the candidate as the current pfile and keep a matching ID-bearing fallback. Verify the original history with DD4 itself. The helper checks the header, ID and checksum. Only DD4 validates the full record structure. Check the latest inventory, position, vault, known rooms and directed links, walk a new room, save and reconnect. Confirm the same ID and a single continuing history. Keep the original checkpoint.
5. If current DD4 has already generated a second ID, preserve both histories and investigate offline. The helper refuses this case to avoid discarding discoveries. For a full rollback choose a consistent checkpoint only after accounting for any newer character progress.

The utility prepares a candidate only. It never installs a pfile or restarts the MUD.
