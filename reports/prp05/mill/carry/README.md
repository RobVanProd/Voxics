# Checking a surface across consecutive edits

[replay.cpp](replay.cpp) reads a volume recording and runs a second
surface consumer. Each original cell has six ordered sample sites.
Neighboring material can change hands while a face stays visible.
We therefore record the first neighboring owner even when it does
not hide the face. A secondary fragment has its own physical recipient
and no longer owns a face on this lattice.

The example operates on 64 sites at a time. After a transfer it
revisits both sides of the interface, replaces their first hits and
reuses sample addresses where the original source still owns the
visible face. New samples get a new page. The next edit reads this
result directly. After every step the program checks the ordered
samples against a full neighbor scan. It also independently expands the
volume's panels and collision boxes and checks the inventory.

To reproduce [revisions.csv](revisions.csv) from the repository root
on Linux, use fresh recording and receipt paths.

~~~sh
make publication-check build/mill_events
p=reports/prp05/mill/carry
g++ -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off \
  -pthread -Iinclude "$p/replay.cpp" build/lab/publish/volume.o \
  build/lab/publish/capture.o build/lab/publish/audit.o \
  build/narrowphase_executor.o -o build/check_surface
build/mill_events --record build/carry.vol --receipt build/carry.live
build/mill_events --replay build/carry.vol --expect build/carry.live --audit
build/check_surface build/carry.vol > build/carry.csv
cmp build/carry.csv "$p/revisions.csv"
~~~

Recording SHA-256 is
`87f878ec871af56c4e8da5600bf745e05354944c2b88f7ca72871a3ccf715077`.
The first row is the intact scene. In each row, `visible` equals
`retained` plus `new`. `changed_readers` counts groups whose first-hit
list changed. `readers_only` is the subset with identical visibility
and identical draw addresses. `multiple_ranges` counts groups drawn
from multiple spans.

Across 183 edits, the checker consumed 46,876,164 visible samples,
including 45,873,218 retained and 1,002,946 new. These are observations
across revisions, so a surviving sample can contribute repeatedly.
125 edits changed a first-hit list without changing that group's draw,
3,017 groups in total. Revision 1629 needed the most new samples at
96,518. The checks are offline. The game still draws merged panels.

GCC 14.2 passed the optimized publication suite and the same suite with
AddressSanitizer and UndefinedBehaviorSanitizer, including 6,144
partial word updates, 256 chained surface edits and malformed inputs.
