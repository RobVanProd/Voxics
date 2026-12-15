CXX ?= g++
CPPFLAGS := -Iinclude -Itests
CXXFLAGS ?= -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off
LDFLAGS ?=
THREADFLAGS := -pthread
SRC := src/brickmap.cpp src/collision.cpp src/manifold.cpp src/plane.cpp src/world.cpp src/narrowphase_executor.cpp
OBJ := $(SRC:src/%.cpp=build/%.o)
TESTS := build/test_math build/test_brickmap build/test_collision build/test_world build/test_overlap build/test_cycle2_geometry build/test_manifold_priority build/test_plane build/test_cycle3_floor build/test_cycle3_cluster build/test_sdf_boundary build/test_cycle3_incoming build/test_candidate_pool build/test_infinite_plane build/test_cycle4_solver build/test_projection_cache build/test_cycle4_wake build/repro_floor build/test_cycle5_normals build/test_cycle5_cache build/test_cycle5_position build/test_cycle5_persistence build/test_cycle6_queries build/test_cycle6_parallel build/test_contact_blocks build/test_linked_support build/test_fixed_history build/test_coverage

.PHONY: all test gate1 repro clean sanitize
all: $(TESTS) build/gate1_bench build/cycle5_column_check

build:
	mkdir -p build

build/%.o: src/%.cpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -MMD -MP -c $< -o $@

build/test_%: tests/test_%.cpp $(OBJ) $(wildcard include/voxics/*.hpp) $(wildcard tests/fixtures/*.hpp) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

build/gate1_bench: apps/gate1_bench.cpp apps/gate1_block_report.hpp $(OBJ) $(wildcard include/voxics/*.hpp) tests/overlap_oracle.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

build/cycle5_column_check: reports/cycle5-column-check.cpp apps/gate1_block_report.hpp $(OBJ) $(wildcard include/voxics/*.hpp) tests/overlap_oracle.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

build/repro_floor: reports/repro_floor.cpp $(OBJ) $(wildcard include/voxics/*.hpp) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

build/repro_missing_contact: reports/repro_missing_contact.cpp $(OBJ) $(wildcard include/voxics/*.hpp) tests/overlap_oracle.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

build/diagnose_gate1: apps/diagnose_gate1.cpp $(OBJ) tests/overlap_oracle.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

# Gate 2 structural solver (docs/gate2-structure-protocol.md). Linked only
# into its own test; the Gate 1 binaries do not include it. Kept out of TESTS
# because candidate 1 fails one frozen criterion (docs/gate2-structure-result.md):
# structure-check exits 1 until that is resolved, and `make test` stays a
# regression suite for the existing components.
build/test_structure: tests/test_structure.cpp build/structure.o build/brickmap.o include/voxics/structure.hpp include/voxics/brickmap.hpp include/voxics/math.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< build/structure.o build/brickmap.o $(LDFLAGS) -o $@

.PHONY: structure-check
structure-check: build/test_structure
	./build/test_structure

build/gate2_split_section: reports/gate2/split_section.cpp build/structure.o build/brickmap.o include/voxics/structure.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< build/structure.o build/brickmap.o $(LDFLAGS) -o $@

test: $(TESTS)
	@set -e; for t in $(TESTS); do ./$$t; done

gate1: build/gate1_bench
	./build/gate1_bench --output reports/gate1

repro: build/repro_floor build/repro_missing_contact
	./build/repro_floor
	./build/repro_missing_contact

sanitize:
	$(MAKE) clean
	$(MAKE) CXXFLAGS='-O1 -g -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer' LDFLAGS='-fsanitize=address,undefined' test

clean:
	rm -rf build

-include $(OBJ:.o=.d)

# Always use a separate object directory. The switch applies to all six
# objects together; never mix fixed kernels with the ordinary library.
FIXED_OBJ := $(SRC:src/%.cpp=build/fixed-work/%.o)
FIXED_FLAGS := $(CPPFLAGS) -DVOXICS_PRP02_FIXED_WORK=1 $(CXXFLAGS) $(THREADFLAGS)
.PHONY: research-fixed
research-fixed: build/fixed-work/gate1_bench build/fixed-work/cycle5_column_check

build/fixed-work:
	mkdir -p $@

build/fixed-work/%.o: src/%.cpp | build/fixed-work
	$(CXX) $(FIXED_FLAGS) -MMD -MP -c $< -o $@

build/fixed-work/gate1_bench: apps/gate1_bench.cpp $(FIXED_OBJ) | build/fixed-work
	$(CXX) $(FIXED_FLAGS) -MMD -MP -MF $@.d -MT $@ $< $(FIXED_OBJ) $(LDFLAGS) -o $@

build/fixed-work/cycle5_column_check: reports/cycle5-column-check.cpp $(FIXED_OBJ) | build/fixed-work
	$(CXX) $(FIXED_FLAGS) -MMD -MP -MF $@.d -MT $@ $< $(FIXED_OBJ) $(LDFLAGS) -o $@

-include $(FIXED_OBJ:.o=.d) build/fixed-work/gate1_bench.d build/fixed-work/cycle5_column_check.d

# A headless user-level check through World::scheduleCut; no change to gate1 assessment.
.PHONY: support-check
build/support_edit_check: apps/support_edit_check.cpp $(OBJ) $(wildcard include/voxics/*.hpp) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(OBJ) $(LDFLAGS) -o $@
support-check: build/support_edit_check
	./build/support_edit_check

# Independent research-only connectivity analyzer; never linked into the Gate 1 world.
.PHONY: connectivity-check
build/test_connectivity_lab: tests/test_connectivity_lab.cpp src/lab/connectivity.cpp include/voxics/lab/connectivity.hpp build/brickmap.o | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< src/lab/connectivity.cpp build/brickmap.o $(LDFLAGS) -o $@
connectivity-check: build/test_connectivity_lab
	./build/test_connectivity_lab

.PHONY: fragment-check
build/test_fragment_handoff: tests/test_fragment_handoff.cpp src/lab/fragments.cpp src/lab/connectivity.cpp include/voxics/lab/fragments.hpp include/voxics/lab/connectivity.hpp $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
fragment-check: build/test_fragment_handoff
	./build/test_fragment_handoff

.PHONY: live-split-check
# Gate 2 release wiring S-series (docs/gate2-release-protocol.md); opt-in lab call.
RELEASE_SRC := src/lab/structural_release.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp src/structure.cpp
build/test_structural_release: tests/test_structural_release.cpp tests/overlap_oracle.hpp $(RELEASE_SRC) include/voxics/structure.hpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(RELEASE_SRC) $(OBJ) $(LDFLAGS) -o $@
.PHONY: release-check
release-check: build/test_structural_release
	./build/test_structural_release
build/test_live_split: tests/test_live_split.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
live-split-check: build/test_live_split
	./build/test_live_split

.PHONY: staged-wall-check
build/test_staged_wall: tests/test_staged_wall.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
staged-wall-check: build/test_staged_wall
	./build/test_staged_wall

.PHONY: rubble-contact-check
build/test_rubble_contact: tests/test_rubble_contact.cpp tests/overlap_oracle.hpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
rubble-contact-check: build/test_rubble_contact
	./build/test_rubble_contact

# Optional command/replay entry point. The default build and test targets do not run it.
.PHONY: replay-check
build/voxics_replay: apps/voxics_replay.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
replay-check: build/voxics_replay build/test_staged_wall
	python3 tests/test_voxics_replay.py ./build/voxics_replay ./build/test_staged_wall examples/staged-wall.voxreplay

.PHONY: rubble-chain-check
build/test_rubble_chain: tests/test_rubble_chain.cpp tests/overlap_oracle.hpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
rubble-chain-check: build/test_rubble_chain
	./build/test_rubble_chain

.PHONY: rubble-spread-check
build/test_rubble_spread: tests/test_rubble_spread.cpp tests/overlap_oracle.hpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
rubble-spread-check: build/test_rubble_spread
	./build/test_rubble_spread

# Rejected research fixture: opt-in evidence only, intentionally not in all/test/CTest.
build/settled_pile_diagnostic: reports/settled-pile-rejected.cpp tests/overlap_oracle.hpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@

# First toy Gate 2 experiment; opt in explicitly, never part of all/test.
.PHONY: gate2-gravity-check
build/test_gate2_gravity_toy: tests/test_gate2_gravity_toy.cpp src/lab/gravity_links.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/gravity_links.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
gate2-gravity-check: build/test_gate2_gravity_toy
	./build/test_gate2_gravity_toy

# Opt-in planar moment proof; leaves the previously accepted weight fixture unchanged.
.PHONY: gate2-bending-check
build/test_gate2_bending_toy: tests/test_gate2_bending_toy.cpp src/lab/bending_links.cpp src/lab/gravity_links.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/bending_links.cpp src/lab/gravity_links.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
gate2-bending-check: build/test_gate2_bending_toy
	./build/test_gate2_bending_toy

# Opt-in toy support-sharing graph. The stock all/test path does not use it.
.PHONY: gate2-support-graph-check
build/test_gate2_support_graph: tests/test_gate2_support_graph.cpp src/lab/support_graph.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(wildcard include/voxics/lab/*.hpp) $(OBJ) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< src/lab/support_graph.cpp src/lab/live_split.cpp src/lab/fragments.cpp src/lab/connectivity.cpp $(OBJ) $(LDFLAGS) -o $@
gate2-support-graph-check: build/test_gate2_support_graph
	./build/test_gate2_support_graph

.PHONY: research-policy-check
research-policy-check: research-fixed build/gate1_bench build/cycle5_column_check
	python3 tests/test_observer_policy.py

# The PRP-05 kit is opt-in. Stock World and Gate 1 targets stay unchanged.
COLLAPSE_SRC := src/lab/collapse/building.cpp src/lab/collapse/contact.cpp src/lab/collapse/dynamics.cpp src/lab/collapse/simulation.cpp
COLLAPSE_OBJ := $(COLLAPSE_SRC:src/lab/collapse/%.cpp=build/collapse/%.o)
COLLAPSE_LIB := $(COLLAPSE_OBJ) build/brickmap.o build/narrowphase_executor.o

build/collapse/%.o: src/lab/collapse/%.cpp | build
	mkdir -p build/collapse
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -MMD -MP -c $< -o $@

build/test_collapse: tests/test_collapse.cpp tests/collapse_oracle.hpp tests/overlap_oracle.hpp include/voxics/lab/collapse/targets.hpp $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(COLLAPSE_LIB) $(LDFLAGS) -o $@

.PHONY: collapse-check
collapse-check: build/test_collapse
	./build/test_collapse

-include $(COLLAPSE_OBJ:.o=.d)

YARD_SRC := apps/collapse/scene.cpp apps/collapse/render.cpp apps/collapse/hud.cpp apps/collapse/player.cpp apps/collapse/art.cpp
YARD_OBJ := $(YARD_SRC:apps/collapse/%.cpp=build/yard/%.o)
YARD_HEADERS := $(wildcard apps/collapse/*.hpp)
SDL2_CONFIG ?= sdl2-config
build/yard/%.o: apps/collapse/%.cpp | build
	mkdir -p build/yard
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -MMD -MP -c $< -o $@

build/voxics_collapse: apps/collapse/main.cpp $(YARD_HEADERS) $(YARD_OBJ) $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -DVOXICS_DESKTOP $$($(SDL2_CONFIG) --cflags) $< $(YARD_OBJ) $(COLLAPSE_LIB) $(LDFLAGS) $$($(SDL2_CONFIG) --libs) -o $@

build/collapse_bench: apps/collapse/main.cpp $(YARD_HEADERS) $(YARD_OBJ) $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(YARD_OBJ) $(COLLAPSE_LIB) $(LDFLAGS) -o $@

build/test_yard: tests/test_yard.cpp $(YARD_HEADERS) $(YARD_OBJ) $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) -Iapps/collapse $(CXXFLAGS) $(THREADFLAGS) $< $(YARD_OBJ) $(COLLAPSE_LIB) $(LDFLAGS) -o $@

.PHONY: play collapse-bench yard-check
yard-check: build/test_yard
	./build/test_yard
play: build/voxics_collapse
	./build/voxics_collapse $(ARGS)
collapse-bench: build/collapse_bench
	./build/collapse_bench --bench $(ARGS)

-include $(YARD_OBJ:.o=.d)

build/edit_survey: reports/prp05/edit_survey.cpp tests/collapse_oracle.hpp tests/overlap_oracle.hpp $(YARD_HEADERS) build/yard/scene.o $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) -Iapps/collapse $(CXXFLAGS) $(THREADFLAGS) $< build/yard/scene.o $(COLLAPSE_LIB) $(LDFLAGS) -o $@
.PHONY: collapse-survey
collapse-survey: build/edit_survey
	./build/edit_survey $(ARGS)

build/plan_survey: reports/prp05/plan_survey.cpp tests/collapse_oracle.hpp tests/overlap_oracle.hpp $(YARD_HEADERS) build/yard/scene.o build/yard/player.o $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) -Iapps/collapse $(CXXFLAGS) $(THREADFLAGS) $< build/yard/scene.o build/yard/player.o $(COLLAPSE_LIB) $(LDFLAGS) -o $@

# Offline, single-file browser build. No server, runtime downloads or ports.
EMXX ?= em++
WEB_SOURCE := src/brickmap.cpp $(COLLAPSE_SRC) $(YARD_SRC) apps/collapse/glb.cpp apps/collapse/web.cpp
WEB_ASSETS := $(wildcard apps/collapse/web/*)
build/yard_wasm.js: Makefile $(WEB_SOURCE) $(YARD_HEADERS) $(wildcard include/voxics/*.hpp include/voxics/lab/collapse/*.hpp src/lab/collapse/*.hpp) | build
	$(EMXX) -std=c++20 -O3 -DNDEBUG -ffp-contract=off -fexceptions -Iinclude -Iapps/collapse $(WEB_SOURCE) \
		--no-entry -sMODULARIZE=1 -sEXPORT_NAME=createVoxics -sSINGLE_FILE=1 -sSINGLE_FILE_BINARY_ENCODE=0 -sENVIRONMENT=worker,node \
		-sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=2097152 \
		-sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPF64,HEAPU8 -o $@
build/Voxics.html: build/yard_wasm.js $(WEB_ASSETS) scripts/bundle_yard.py scripts/yard_blue.py
	python3 scripts/bundle_yard.py $< $@
.PHONY: web
web: build/Voxics.html

.PHONY: yard-parity
yard-parity: build/collapse_bench build/yard_wasm.js build/yard_export
	node tests/yard_parity.cjs $^

build/yard_export: apps/collapse/export.cpp $(YARD_HEADERS) build/yard/glb.o build/yard/scene.o build/yard/player.o build/yard/art.o $(COLLAPSE_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< build/yard/glb.o build/yard/scene.o build/yard/player.o build/yard/art.o $(COLLAPSE_LIB) $(LDFLAGS) -o $@

.PHONY: yard-glb
yard-glb: build/yard_export
	./build/yard_export build/Yard-04.glb pier
	./build/yard_export build/Yard-04-intact.glb intact

-include build/yard/glb.d

# The Mill. This local-voxel experiment is opt-in just like Yard 04.
MILL_SRC := src/lab/mill/site.cpp src/lab/mill/skin.cpp src/lab/mill/support.cpp src/lab/mill/rigid.cpp src/lab/mill/grains.cpp src/lab/mill/world.cpp
MILL_GAME := apps/mill/render.cpp apps/mill/game.cpp apps/mill/overlay.cpp
MILL_OBJ := $(MILL_SRC:src/lab/mill/%.cpp=build/mill/%.o) $(MILL_GAME:apps/mill/%.cpp=build/mill/%.o)
MILL_LIB := $(MILL_OBJ) build/collapse/contact.o build/narrowphase_executor.o
build/mill/%.o: src/lab/mill/%.cpp | build
	mkdir -p build/mill
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -MMD -MP -c $< -o $@
build/mill/%.o: apps/mill/%.cpp | build
	mkdir -p build/mill
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -MMD -MP -c $< -o $@
-include $(MILL_OBJ:.o=.d)

build/voxics_mill: apps/mill/main.cpp apps/mill/gl.cpp $(wildcard apps/mill/*.hpp) $(MILL_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -DVOXICS_DESKTOP $$(sdl2-config --cflags) $< apps/mill/gl.cpp $(MILL_LIB) $(LDFLAGS) $$(sdl2-config --libs) -o $@
build/test_mill_gl: tests/test_mill_gl.cpp apps/mill/gl.cpp $(wildcard apps/mill/*.hpp) $(MILL_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -Iapps/mill $$(sdl2-config --cflags) $< apps/mill/gl.cpp $(MILL_LIB) $(LDFLAGS) $$(sdl2-config --libs) -o $@
.PHONY: mill-gl-check
mill-gl-check: build/test_mill_gl
	./build/test_mill_gl
build/mill_bench: apps/mill/main.cpp $(wildcard apps/mill/*.hpp) $(MILL_LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(MILL_LIB) $(LDFLAGS) -o $@
.PHONY: mill mill-bench
mill: build/voxics_mill
	./build/voxics_mill $(ARGS)
mill-bench: build/mill_bench
	./build/mill_bench --bench $(ARGS)

.PHONY: mill-check
build/test_mill: tests/test_mill.cpp tests/mill_oracle.hpp $(wildcard apps/mill/*.hpp) $(MILL_LIB)
	$(CXX) $(CPPFLAGS) -Iapps/mill $(CXXFLAGS) $(THREADFLAGS) $< $(MILL_LIB) $(LDFLAGS) -o $@
mill-check: build/test_mill
	./build/test_mill
	python3 -B tests/test_mill_metrics.py

# Capture replay. The volume implementation needs only the worker pool.
PUBLISH_OBJ := build/lab/publish/volume.o build/lab/publish/audit.o build/lab/publish/capture.o
build/lab/publish/%.o: src/lab/publish/%.cpp | build
	mkdir -p build/lab/publish
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) -MMD -MP -c $< -o $@
-include $(PUBLISH_OBJ:.o=.d)
build/mill_events: apps/mill/events.cpp $(wildcard apps/mill/*.hpp) $(MILL_LIB) $(PUBLISH_OBJ)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(MILL_LIB) $(PUBLISH_OBJ) $(LDFLAGS) -o $@
.PHONY: mill-events
mill-events: build/mill_events
	./build/mill_events $(ARGS)

build/test_publication: tests/test_publication.cpp $(PUBLISH_OBJ) build/narrowphase_executor.o $(wildcard include/voxics/lab/publish/*.hpp)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(THREADFLAGS) $< $(PUBLISH_OBJ) build/narrowphase_executor.o $(LDFLAGS) -o $@
.PHONY: publication-check
publication-check: build/test_publication
	./build/test_publication
mill-check: publication-check

# Keystone Isle, the browser game in game/ (separate from the default build).
# game: production single-file build; game-check: unit tests, the nine-hole
# solvability harness and the tee audit. Needs node and the game's npm deps.
.PHONY: game game-check
game:
	cd game && node build.mjs

game-check:
	cd game && node build.mjs --tests && node dist/tests.mjs && node dist/holes-check.mjs && node dist/tee-check.mjs && node dist/cam-check.mjs
