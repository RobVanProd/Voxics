# Mill brittle glass

Rob, 2026-12-14: "windows in voxics don't act like glass." Before this
change, a Mill window behaved like weak masonry:
* A cut bored a round hole and left the rest of the pane standing.
* Panes rode falling wall sections intact and landed intact.
* Cut glass merged into six-cell chips with the brick around it.

## What changed (opt-in: `Settings::brittleGlass`, `--glass`)

A pane here is one lite: a 6-connected group of glass cells between trim
bars. Each window has four lites. With `brittleGlass` on:

1. **Tool cut.** Any cut that removes a glass cell removes the whole lite,
   whether it is in the standing structure or in a moving body.
2. **Impact of the carrying body.** When a body takes any contact that the
   rigid solver already counts as an impact (closing speed at least
   1.25 m/s, which also feeds `Body::shock`), every pane it carries
   shatters. The remaining frame is regrouped into new bodies; if the same
   impact meets the existing fracture rule, it is split by that rule.
3. **Debris strike on standing material.** A body hitting standing
   material, under the solver's existing condition (impulse above 125 and
   closing speed of at least 1.25 m/s), shatters every standing pane with a
   cell within 0.5 m of the contact centre on the next step.
4. **Shards.** Glass is binned in 2-cell cubes and never mixed with other
   material, so a lite breaks into many small dark shards. Shards get a
   deterministic spray of up to 0.6 m/s.

Shards are ordinary chips. Inventory is conserved: glass moves from
fixed or riding into Cut or Impact chips. `Metrics::shattered` counts glass
cells shattered beyond those the tool removed directly.

This is a threshold rule, not a stress model. A pane has no strength,
crack path or partial cracking. It fails whole when one of the three events
above touches it. Shards are one-way chips, as before. Transparency is
unchanged: panes still render as the opaque sky-tinted surface.

## Why it is off by default

With the rule on, the exact shipped demonstration take no longer meets its
own content check, "missing collapse" (`drop > 0.25`). It ends at drop
0.1827 against 0.5761 by default. That check was authored for the default
rule. Every other long-take integrity check passes, at 1 and 4 workers with
identical hashes. Default mode is bit-identical to the previous engine:
37 s hash 978272044109666142, final 5355057393628312585, at both 1 and 4
workers. Changing the authored demonstration until it passes would amount
to tuning to the check, so neither the demonstration nor the check was
changed.

How the cause was found:

* **Where it diverges.** The runs diverge at the first scripted cut (tick
  151), where whole lites remove 76 more glass cells. At tick 1611 a
  92k-cell section is released carrying 1553 glass cells. Its first counted
  impact at tick 1620 shatters the glass and splits the frame once. The
  pieces then come to rest upright and are asleep by tick 1700. Default
  mode keeps fracturing the same section until it topples.
  (`trace-default.txt`, `trace-glass.txt`; images below.)
* **Bisect (temporary switches, not committed; `bisect.txt`).** Final drop:
  | Rules active | Final drop |
  |---|---:|
  | All three | 0.1827 |
  | Without the standing rule | 0.1827 |
  | Without the body rule | 0.5720 |
  | Without the cut rule | 0.6884 |

  The stall needs the cut and body rules together, which points to
  trajectory sensitivity rather than one rule suppressing collapse.
* **Sensitivity (`variants.cpp`, `variants.txt`).** Variant k delays every
  scripted cut by k ticks and moves it k cm.
  * Default rule: drop 0.555 to 0.738 in all 12 variants.
  * Brittle glass: drop 0.543 to 0.730 in 11 of 12 variants. The exception
    is variant 0, the exact shipped take.
  * The medians are 0.574 (default) and 0.565 (glass).
  * At the end, 0 glass cells still ride bodies in every glass variant,
    against 342 to 1783 by default.

  The data show no systematic weakening of the collapse. But 1 of 12
  against 0 of 12 cannot exclude a small rise in the chance of a stall.

![tick 175, default left, brittle glass right](../../reports/mill-glass/default-vs-glass-tick175.jpg)
![tick 2700, default left, brittle glass right](../../reports/mill-glass/default-vs-glass-tick2700.jpg)

## Verification (`make mill-check`, `./build/test_mill --full`)

* **Cut controls.** One brush cut on the middle cell of 34 of the 235 lites:
  * Default mode leaves part of every cut lite standing. Glass mode removes
    exactly the oracle lite and changes nothing else, by exact owner-set
    equality over all 348,751 cells.
  * Shards are glass-only and at most two cells across.
  * The shattered count is exact and glass inventory is conserved.
  * Replay and 1 vs 2 workers match after one second.
* **Debris-strike controls.** 28 injected strikes on standing panes.
  Exactly the oracle set fails (every lite with a cell within 0.5 m), with
  Impact origin and standing parent. The default mode ignores injected
  strikes. In the demonstration take itself this rule fired zero times, so
  the controls are its only measured coverage.
* **Glass long take.** The 1 and 4 worker hashes are identical per tick.
  * Solver penetration is 14.1 mm and SAT peaks are 1.2 / 2.9 / 9.4 mm
    (moving / retained / floor), all within the 25 mm limit. Travel is
    0.074.
  * All bodies are asleep and chips settle by tick 1912.
  * 1603 glass cells shattered on impact and none are left riding bodies.
* **Timing.** One headless run each, 2220 ticks, 3 draw and 2 physics
  workers. Changed-frame P99 is 11.02 ms with glass and 10.06 ms by
  default; no frame went over 16.67 ms in either mode. The commit of the
  largest transfer took 5.23 ms against 2.86 ms. The trajectories differ
  (the glass take has a smaller collapse), so this is not a like-for-like
  cost comparison.

## Decision (2026-12-14)

**Brittle glass stays opt-in (`--glass`); the default is unchanged.** Rob
delegated the research decisions ("Act more autonomously … I trust your
judgement on the data"). The coordinating session recommended this and
the data supports it.

The earlier options were:
1. keep the rule opt-in;
2. make it the default and re-author the demonstration;
3. make it the default and lower the collapse threshold.

**Neutrality.** Two pre-registered sweeps followed.
* **Sweep 1** ([protocol and result](mill-glass-sweep-protocol.md))
  passed formally. It turned out to hold only 4 distinct trajectories, so
  it is not used as evidence.
* **Sweep 2** ([protocol and result](mill-glass-sweep2-protocol.md))
  covers 24 distinct x shifts and passes every criterion:
  * 23 pairs collapse in both modes;
  * none collapses only with glass off;
  * one collapses only with glass on, because the *default* missed at
    −2.75 cm;
  * the median drop difference is +0.0124.

Glass is therefore neutral for the demonstration collapse on that sweep.

**What the variant-0 miss means (inferred).** The demonstration's collapse
check is fragile under centimetre shifts in either mode. The exact take's
miss with glass is a property of that check, not evidence that glass
suppresses collapse.

**If glass becomes the default.** Making glass the default later would be
reported as a content change. It would also need the exact take's
collapse check to be resolved, by re-authoring the take, not by lowering
the threshold.

## Reproduce

    make -j4 build/test_mill build/mill_bench
    ./build/test_mill --full
    ./build/mill_bench --bench --headless --demo --frames 2220 --glass
    g++ -Iinclude -Itests -Iapps/mill -O3 -DNDEBUG -DGLASS_FLAG -DGLASS_METRICS -std=c++20 \
        -ffp-contract=off -pthread reports/mill-glass/variants.cpp build/mill/*.o \
        build/collapse/contact.o build/narrowphase_executor.o -o build/mill_glass_variants
    ./build/mill_glass_variants 0 glass
