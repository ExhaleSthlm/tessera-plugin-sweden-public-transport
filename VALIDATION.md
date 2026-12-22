# Validation

Results are scoped to each version and the checks stated below. Historical notes are not the current repository or deployment status.

## Current version: 0.3.0

Local checks on 2026-12-21 with ESPHome 2026.11.1 for simulator builds.

- Tessera 0.4.113 and 0.4.124 passed manifest checks and 19 mapping tests each with Python 3.13.
- Strict preview on 0.4.124 produced 219 images across CYD, Guition, Waveshare portrait and Guition 10.1-inch, with 22 informational findings and zero layout warnings.
- Strict Guition preview on 0.4.113 including the 1×3 grid produced 96 images and zero layout warnings. Separate simulator ports isolated the two runs.
- Checked the 12-departure example on Guition and both six-row pages on CYD. The Guition 1×3 tile still shows three departures above the stale warning.
- Regenerated store.png. Flash and memory budgets are estimates. The simulator runs used fixtures and made no live Trafiklab calls.

### Hardware test

The maintainer installed 0.3.0 from a local Tessera test folder on a Guition 4-inch display and confirmed that the plugin worked.

## Historical validation: 0.2.2

Compatibility check on 2026-12-21 (local, Python 3.13 for the checks and tests):

- Manifest validation and all 19 mapping tests passed on Tessera 0.4.89 (API 0.14) and 0.4.124 (API 0.32) using the matching tool revisions pinned in CI.
- The strict Guition simulator run on 0.4.124 with ESPHome 2026.11.1 produced 54 pictures and zero warnings. The 1×3 stale-data example showed three departures above the warning.
- No physical device or live Trafiklab requests were used.

Checked on 2026-10-19 against Tessera 0.4.89 / firmware 0.57.0.

- Manifest validation and whitespace checks passed.
- Strict host compilation/rendering on CYD, Guition, Waveshare portrait and Guition 10.1-inch passed with zero warnings.
- Added a stale-data fixture with cached departures using epoch timestamps; inspected small and large tile renders in the resulting preview set. The source/warning label now uses the full tile content width and right alignment, without changing its height or departure positions.
- Regenerated store.png. No physical firmware installation performed; a firmware rebuild is needed for this C++ change.
- Data mapping is unchanged; the 19 mapper test results below belong to 0.2.1 and were not rerun for this layout-only fix.

## Historical validation: 0.2.1

Checked on 2026-10-18 against Tessera 0.4.89 / firmware 0.57.0, commit 9f6ab3c68d420f454fb905466696063b1d789049.

- Manifest validation: passed; requires plugin API 0.12.
- Nineteen tests using the real Tessera mapper and Plugins.asks: passed. Covers searchable stop values, selected-line expansion, both directions, global sorting/limit, empty selection, duplicates, old scalar values, and shared cache keys for multiple lines and their choice lookup.
- Strict host compilation/rendering on CYD, Guition, Waveshare portrait and Guition 10.1-inch, including 1x3 grids: passed, zero warnings.
- Visually checked three Guition bus rows, aligned times, separate attribution and the empty-line prompt, plus small/large previews and regenerated store image.
- CI is pinned to the released 0.4.89 core. No API keys or live Trafiklab requests were used for validation.
- Not tested here: interactive selection in the user's running HA editor, a cross-compiled ESP32 firmware image, or installation on physical hardware. Old scalar stop/line settings require reselection as documented.

## Historical validation: 0.1.3

- Fourteen mapper tests and API 0.10 manifest validation passed.
- Final layout rendered on all four default boards, including additional 1x3 grids: zero warnings. The preview run started before the version-only bump from 0.1.2 to 0.1.3.
- Guition 1x3 bus preview confirms three departure rows, aligned times and separate attribution below them.
- GitHub Actions now use checkout v5, setup-python v6 and upload-artifact v6; all declare Node.js 24. YAML and shell syntax checked locally; hosted CI must run after push.
- No physical firmware installation performed.

## Historical validation: 0.1.2

- Manifest validation against API 0.10: passed.
- Fourteen deterministic mapper tests: passed, including line-choice deduplication, sorting, independent selection and empty responses.
- Strict simulator compilation/rendering on all four default screens: passed, zero layout warnings.
- Editor source reviewed: dependent choices reload with the stop, but do not expose a clear/empty entry in Tessera 0.4.88. This limitation is documented.
- Live editor interaction and physical screen installation have not been tested for this version.

## Historical validation: 0.1.1

Checked on 2026-10-17.

- Manifest check against API 0.10 and all twelve mapper tests: passed.
- Strict rendering on CYD, Guition, Waveshare portrait and Guition 10.1-inch: passed, zero warnings.
- Additional Guition 1x3 grid rendering: passed, zero warnings.
- Visually checked compact source credit and three departure rows on Guition, plus small and large screen previews and the regenerated store image.
- Firmware has not been installed on the physical screen by this change.

## Historical validation: 0.1.0

Checked on 2026-10-17.

- Tessera manifest validation against released plugin API 0.10: passed.
- Twelve deterministic tests using Tessera's real mapper: passed. Includes two bus lines in both directions, metro filtering in a mixed stop group, cancellations, stop lookup, summer/winter timestamps, ordering, payload budget and the 31-day request estimate.
- Live stop lookup and departure response mapping: verified for the two README example stops. Both response sizes were below 64 KiB. Only public transit response data was retained temporarily, without credentials.
- Host compilation and strict rendering on CYD, Guition 4-inch, Waveshare 4.3-inch portrait and Guition 10.1-inch: passed, zero layout warnings. The compiler emitted existing Tessera core warnings. The samples exercise next departure, list, timetable-only, empty and failed states in light and dark themes. Screen text previews use English; Swedish translations have matching keys and destination text includes Swedish characters.
- After adding name lookup and restoring the 60-second interval: strict Guition rendering passed again, zero layout warnings.
- Generated store.png with the upstream store-image tool and visually inspected it, plus small and large screen images.
- Credential-pattern scan: no embedded key in plugin source, documentation or test data.

Reference checkouts:

- tessera-plugins: a625674da86a6f2ba7577626407c26224ca9378c
- homeassistant_espscreen: 6943c3138e4523aff13bd1f0f1d8f0b8dab45dd0

Not yet verified:

- Physical Guition firmware build, installation, memory consumption and touch behavior.
- End-to-end stop selection in a running Tessera editor.
- User-configurable polling intervals, daily schedules and an editor quota estimate are not implemented: the current manifest does not support them.

Authentication decision: the owner approved the documented query method; the manifest uses a secret placeholder. Candidate headers returned HTTP 400 and are not used.

At the end of the initial 0.1.0 validation, no firmware had been uploaded and no GitHub commit, push or release had been made. Subsequent commits and pushes are recorded in Git history.
