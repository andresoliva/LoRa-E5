#!/usr/bin/env bash
# Creates the LoRa-E5 backlog on GitHub: labels, milestones and one issue per bug.
#
#   bash tools/create-backlog.sh            # create everything
#   DRY_RUN=1 bash tools/create-backlog.sh  # print what it would do
#
# Run from Git Bash or MSYS2 inside the repository, after `gh auth login`.
# Safe to run again: labels are updated, existing milestones and issues
# (same title) are skipped.
set -uo pipefail
REPO="${REPO:-andresoliva/LoRa-E5}"

# ---- find gh (MSYS2 does not inherit the Windows PATH by default)
GH=gh
if ! command -v gh >/dev/null 2>&1; then
  for p in "/c/Program Files/GitHub CLI/gh.exe" "/c/Program Files (x86)/GitHub CLI/gh.exe"; do
    [ -x "$p" ] && GH="$p" && break
  done
fi
run() { if [ "${DRY_RUN:-0}" = 1 ]; then printf 'DRY: %q ' "$@"; echo; else "$@"; fi; }

if [ "${DRY_RUN:-0}" != 1 ]; then
  "$GH" --version >/dev/null 2>&1 || { echo "gh not found: install GitHub CLI and reopen the terminal"; exit 1; }
  "$GH" auth status >/dev/null 2>&1 || { echo "Not logged in: run 'gh auth login' first"; exit 1; }
fi

# ---- labels
lbl() { run "$GH" label create "$1" --repo "$REPO" --color "$2" --force >/dev/null && echo "label  $1"; }
lbl type:bug d73a4a;  lbl type:feature a2eeef; lbl type:chore cfd3d7; lbl type:docs 0075ca; lbl type:test 5319e7
lbl sev:critical b60205; lbl sev:high d93f0b; lbl sev:medium fbca04; lbl sev:low c2e0c6
lbl area:memory 1d76db; lbl area:at-parser 1d76db; lbl area:serial 1d76db; lbl area:api 1d76db; lbl area:build 1d76db
lbl needs-hardware 006b75; lbl needs-info d876e3; lbl blocked 000000

# ---- milestones
existing_ms=""
[ "${DRY_RUN:-0}" != 1 ] && existing_ms=$("$GH" api "repos/$REPO/milestones?state=all&per_page=100" --jq '.[].title' 2>/dev/null)
ms() {
  if grep -qxF "$1" <<<"$existing_ms"; then echo "milestone $1 (exists)"; return; fi
  if [ -n "${2:-}" ]; then run "$GH" api "repos/$REPO/milestones" -f title="$1" -f due_on="$2" >/dev/null
  else run "$GH" api "repos/$REPO/milestones" -f title="$1" >/dev/null; fi
  echo "milestone $1"
}
ms "Infrastructure"      2026-12-03T23:59:59Z
ms "v1.1.4"              2026-12-13T23:59:59Z
ms "v1.2.0"              2026-12-20T23:59:59Z
ms "Hardware validation"

# ---- issues: iss "title" "labels" "milestone" "location" "actual" "expected"
existing_issues=""
[ "${DRY_RUN:-0}" != 1 ] && existing_issues=$("$GH" issue list --repo "$REPO" --state all --limit 500 --json title --jq '.[].title' 2>/dev/null)
created=0; skipped=0
iss() {
  if grep -qxF "$1" <<<"$existing_issues"; then echo "skip   $1"; skipped=$((skipped+1)); return; fi
  local body="### Location
$4

### Actual behaviour
$5

### Expected behaviour
$6

### Reproduction
Host test against the Wio-E5 simulator (test/sim), written in the fix PR."
  run "$GH" issue create --repo "$REPO" --title "$1" --label "$2" --milestone "$3" --body "$body" >/dev/null \
    && { echo "issue  $1"; created=$((created+1)); }
}

# Infrastructure (closed by the Phase 0 PR)
iss "Host build, Wio-E5 simulator and Unity test harness" "type:chore,area:build" "Infrastructure" \
  "test/, Makefile" "No way to test the library without a module." "make test builds src/ on the PC and runs Unity tests against a simulated module."
iss "CI: host tests, simulator self-test, cppcheck, Arduino build and lint" "type:chore,area:build" "Infrastructure" \
  ".github/workflows/ci.yml" "No CI." "Checks run on every PR."

# v1.1.4: memory safety
iss "B01 readBuffer: uninitialised index and wrong clear size" "type:bug,sev:critical,area:memory" "v1.1.4" \
  "readBuffer, l.140-160" "index uninitialised; strncpy clears sizeof(recv_buf) bytes of the caller buffer; no terminator. cppcheck: legacyUninitvar." \
  "Writes at most length-1 bytes and terminates the string."
iss "B02 at_send_check_response: unbounded recv_buf and strcpy" "type:bug,sev:critical,area:memory" "v1.1.4" \
  "at_send_check_response, l.206 and l.248" "recv_buf[index++] has no bound; strcpy into p_response of unknown size. Caught by SAN=1 (bounds-strict) with a 700-byte response." \
  "Reception stops at the buffer size; caller passes the response buffer size."
iss "B03 physTypeStr out of sync with _physical_type_t" "type:bug,sev:critical,area:at-parser" "v1.1.4" \
  "physTypeStr l.38, used l.410; enum in LoRa-E5.h l.105" "10 names for 14 enum values (US915OLD and CN779 missing): AU915 sends AS923, KR920 sends STE920; STE920, IN865, RU864, UNINIT read out of bounds." \
  "Every band sends its own name; static_assert on table size."
iss "B04 getbitRate: NULL and uninitialised buffer on unexpected response" "type:bug,sev:high,area:at-parser" "v1.1.4" \
  "getbitRate, l.369-386" "substr read uninitialised if +DR: missing; strstr(pstr+4) on NULL. cppcheck: legacyUninitvar." \
  "Returns an error without touching invalid memory."
iss "B05 transferPacket: unbounded sprintf into cmd" "type:bug,sev:high,area:memory" "v1.1.4" \
  "transferPacket, l.666" "sprintf copies an unbounded string into cmd[556]; length ignored." \
  "snprintf with sizeof(cmd); reject messages that do not fit."

# v1.1.4: wrong results
iss "B06 '=+' instead of '+=' (19 occurrences)" "type:bug,sev:high,area:at-parser" "v1.1.4" \
  "l.274-313, 364, 444-456, 565, 668-695, 1086-1095, 1223" "Times are overwritten, not accumulated; transferPacket returns only the Done time. make lint lists all 19." \
  "Times accumulate; make lint passes the '=+' rule."
iss "B07 getbitRate: every SF branch assigns SF12" "type:bug,sev:high,area:at-parser" "v1.1.4" \
  "getbitRate, l.389-394" "Bitrate is always computed for SF12 (DR0 and DR5 both give 250 bit/s in the simulator)." "Each SF string maps to its own enum value."
iss "B08 getChannel: wrong ACK string and duplicate command" "type:bug,sev:medium,area:at-parser" "v1.1.4" \
  "getChannel, l.563-565" "Sends AT+CH twice; second check expects +ADR: ON." "One command, checked against +CH:."
iss "B09 int startMillis mixed with unsigned millis()" "type:bug,sev:medium,area:serial" "v1.1.4" \
  "l.143, l.172" "Signed/unsigned comparison; breaks on 16-bit int and at wrap-around." "unsigned long and wrap-safe subtraction."
iss "B10 setSpreadFactor compares enum with NULL" "type:bug,sev:low,area:at-parser" "v1.1.4" \
  "setSpreadFactor, l.478" "SF==NULL works only because SFX is 0 (-Wpointer-arith)." "Compare with SFX."
iss "B14 misleading strncpy clears" "type:bug,sev:low,area:memory" "v1.1.4" \
  "l.145, l.178" "Commented as fill with spaces; writes a space then zeros." "Plain terminator or memset with the right size."
iss "B16 getReceiveWindowFirst sends the address of time()" "type:bug,sev:high,area:at-parser" "v1.1.4" \
  "getReceiveWindowFirst, l.872" "'time' is not declared, so it resolves to the C library function; AT+RXWIN1TRY sends a pointer as %d (-Wformat)." \
  "Sends the intended number of RX1 tries."
iss "B17 setConfirmedMessageRetryTime expects +RETRY= instead of +RETRY:" "type:bug,sev:medium,area:at-parser" "v1.1.4" \
  "setConfirmedMessageRetryTime, l.862-864" "ACK string \"+RETRY=%d\" never matches the module's \"+RETRY: n\"; always reports failure." \
  "Checks \"+RETRY: n\"."
iss "B18 setOTAAJoin(FORCE) sends a normal JOIN" "type:bug,sev:medium,area:at-parser" "v1.1.4" \
  "setOTAAJoin, l.997" "FORCE sends AT+JOIN, so a forced re-join never happens when already joined." "Sends AT+JOIN=FORCE."
iss "B19 transferPacketP2PMode(char*) sends AT+TXLRSTR" "type:bug,sev:high,area:at-parser" "v1.1.4" \
  "transferPacketP2PMode, l.1108" "Command lacks TEST=, so the module answers unknown command; P2P string send never works." \
  "Sends AT+TEST=TXLRSTR,\"...\"."
iss "B21 getTransmissionPower uses an uninitialised power value" "type:bug,sev:medium,area:api" "v1.1.4" \
  "getTransmissionPower, l.1189-1208" "tx_power_consumption uninitialised when freq_band <= 800 or txPower is not listed. cppcheck: uninitvar." \
  "Every path sets it, or the function returns an error value."
iss "B23 setClassType sends an uninitialised class letter" "type:bug,sev:medium,area:api" "v1.1.4" \
  "setClassType, l.944-958" "An invalid type leaves class_X unset and sends it as AT+CLASS=?. cppcheck: legacyUninitvar." \
  "Invalid type returns an error without sending a command."
iss "B24 constructor leaves members uninitialised" "type:bug,sev:low,area:api" "v1.1.4" \
  "LoRaE5Class(), l.42" "baud_rate_set, bitRate, SF_last, BW_last, FREQBAND_last and the buffers are not initialised. cppcheck: uninitMemberVar." \
  "Constructor initialises every member; getters before init() return defined values."

# v1.2.0: design
iss "B11 initSerial copies C++ objects with memcpy" "type:bug,sev:critical,area:serial,needs-hardware" "v1.2.0" \
  "initSerial, l.69 and l.82" "memcpy of UART objects, l.82 from a destroyed local: undefined behaviour. cppcheck: memsetClass (error)." \
  "Class holds a Stream pointer or reference; no object copies."
iss "B12 init() hangs forever when module not found" "type:bug,sev:medium,area:api" "v1.2.0" \
  "init(), l.130 and l.137" "while(1) on detection failure." "init() returns bool; existing sketches still compile."
iss "B15 library.properties version, tags and depends" "type:chore,sev:medium,area:build" "v1.2.0" \
  "library.properties, git tags" "version=1.1.1; tags v1.1.0, V1.1.1, V1.1.3; depends lists products." \
  "One tag format vX.Y.Z matching library.properties; arduino-lint passes."

# Hardware validation
iss "B13 stray space in AT+KEY= APPKEY and AT+DR= commands" "type:bug,area:at-parser,needs-hardware" "Hardware validation" \
  "l.311, l.410" "Space after '='; unknown whether the module accepts it (simulator: --strict)." "Verified on a Wio-E5; fixed if rejected."
iss "B20 P2P TX waits for Done but module prints TX DONE" "type:bug,area:at-parser,needs-hardware" "Hardware validation" \
  "transferPacketP2PMode, l.1109 and l.1126" "Waits for \"Done\"; the module is expected to print \"+TEST: TX DONE\", so sends report failure." \
  "Confirm the module's text on hardware, then match it."
iss "B22 RFCFG sends SF as a bare number" "type:bug,area:at-parser,needs-hardware" "Hardware validation" \
  "initP2PMode, l.1088" "Sends 868,7,125,...; spec examples use SF7 (simulator: --strict rejects it)." \
  "Confirm on hardware which form the module accepts."

echo
echo "Done: $created issues created, $skipped already existed. 4 milestones, 17 labels."
