#!/usr/bin/env bash
# Run after build_portal2_linux.py. Link against the actual VPC archive.
set -euo pipefail
ulimit -c 0
if [[ -n ${PETI_RETAIL_DIR:-} ]]; then
    PETI_RETAIL_DIR=$(realpath -e "$PETI_RETAIL_DIR")
fi
cd "$(dirname "$0")/.."
mkdir -p "$HOME/puzzlemaker_bins"
export TMPDIR
TMPDIR=$(mktemp -d "$HOME/puzzlemaker_bins/tests.XXXXXXXX")
trap 'rm -rf "$TMPDIR"' EXIT
export LD_LIBRARY_PATH="$PWD/../../game/bin${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
data=../../game/portal2_dlc2
for test in save wheel cursor items goo antline_obstacles indicator_panels laser rail piston panel door vmf assets barrier frame replay shell complex vmf_chunks; do
    extra=()
    if [[ $test == vmf_chunks ]]; then
        extra=(../public/chunkfile.cpp ../lib/public/linux64/tier2.a)
    fi
    "${CXX:-clang++}" -std=gnu++11 -m64 -msse3 -DGNUC -DCOMPILER_GCC -D_LINUX -DLINUX \
        -DPOSIX -D_POSIX -DPLATFORM_64BITS -DNO_STEAM -DPORTAL2 -DPORTAL2_PUZZLEMAKER \
        -DSOURCE1=1 -DVPROF_LEVEL=1 -D_DLL_EXT=.so -fms-extensions -fasm-blocks \
        -Wno-deprecated-register -Wno-return-type-c-linkage -Wno-invalid-offsetof \
        -Wno-expansion-to-defined -Wno-ignored-attributes -Wno-write-strings -Wno-c++11-narrowing \
        -I. -isystem ../common -isystem ../public -isystem ../public/tier0 -isystem ../public/tier1 \
        -include tier0/platform.h -UNDEBUG "tests/${test}_test.cpp" "${extra[@]}" \
        -Wl,--start-group ../lib/common/linux64/puzzlemaker_lib.a \
        ../lib/public/linux64/{tier1,mathlib,interfaces,png}.a -Wl,--end-group \
        -L../../game/bin -ltier0 -lvstdlib -lpthread -ldl -lz -o "$TMPDIR/$test"
    echo "Running $test"
    case "$test" in
        complex)
            "$TMPDIR/complex" "$data/scripts/editoritems.txt" "$TMPDIR/complex.p2c" "$TMPDIR/complex.vmf"
            if [[ -f ../../game/bin/portal2.fgd && -d ../../game/sdk_content/maps/instances/p2editor ]]; then
                (
                    cd ../../game
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/complex.vmf"
                    test -s "$TMPDIR/complex.prt"
                    test ! -e "$TMPDIR/complex.lin"
                    python3 -B ../src/puzzlemaker/tests/check_complex_bsp.py "$TMPDIR/complex.bsp"
                    python3 -B ../src/puzzlemaker/tests/check_peti_entrance.py "$TMPDIR/complex.bsp"
                )
            fi ;;
        vmf_chunks)
            # CChunkFile writes CRLF. Check every other byte, including
            # repeated outputs, field separators and overlay side lists.
            (
                cd ../../game
                mkdir "$TMPDIR/rewritten"
                maps=("$TMPDIR"/*.vmf)
                if [[ -d "$TMPDIR/palette" ]]; then maps+=("$TMPDIR"/palette/*.vmf); fi
                for map in "${maps[@]}"; do
                    copy="$TMPDIR/rewritten/${map##*/}"
                    "$TMPDIR/vmf_chunks" "$map" "$copy"
                    diff -q --strip-trailing-cr "$map" "$copy"
                done
                echo "VMF chunk round trip passed for ${#maps[@]} maps"
            ) ;;
        wheel|cursor) "$TMPDIR/$test" ;;
        items)
            if [[ ${PETI_TEST_PALETTE:-0} == 1 ]]; then
                mkdir "$TMPDIR/palette"
                "$TMPDIR/items" "$data/scripts/editoritems.txt" "$TMPDIR/palette"
                (
                    cd ../../game
                    maps=("$TMPDIR"/palette/*.vmf)
                    test "${#maps[@]}" == 32
                    for map in "${maps[@]}"; do
                        echo "Compiling ${map##*/}"
                        bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$map"
                        test -s "${map%.vmf}.bsp"
                        test -s "${map%.vmf}.prt"
                        test ! -e "${map%.vmf}.lin"
                        if [[ $map == */ITEM_PAINT_SPLAT_* ]]; then
                            bsp=${map%.vmf}.bsp
                            test "$(grep -ac '"min_speed" "0"' "$bsp")" -ge 2
                            test "$(grep -ac '"max_speed" "0"' "$bsp")" -ge 2
                            if grep -aqF '$max_blob_speed' "$bsp"; then
                                echo "Unresolved gel speed in $bsp" >&2
                                exit 1
                            fi
                        fi
                    done
                    echo "All 32 palette maps compiled without leaks"
                )
            else
                "$TMPDIR/items" "$data/scripts/editoritems.txt"
            fi ;;
        goo)
            "$TMPDIR/$test" "$data/scripts/editoritems.txt" "$TMPDIR/pool.vmf"
            if [[ -f ../../game/bin/portal2.fgd && -d ../../game/sdk_content/maps/instances/p2editor ]]; then
                (
                    cd ../../game
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/pool.vmf"
                    test -s "$TMPDIR/pool.prt"
                    test ! -e "$TMPDIR/pool.lin"
                    grep -aiq 'toxicslime_a2_bridge_intro' "$TMPDIR/pool.bsp"
                    grep -aq 'SilentDissolve' "$TMPDIR/pool.bsp"
                )
            fi ;;
        antline_obstacles)
            "$TMPDIR/$test" "$data/scripts/editoritems.txt" "$TMPDIR/dense.vmf"
            if [[ -f ../../game/bin/portal2.fgd && -d ../../game/sdk_content/maps/instances/p2editor ]]; then
                (
                    cd ../../game
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/dense.vmf"
                    test -s "$TMPDIR/dense.prt"
                    test ! -e "$TMPDIR/dense.lin"
                    python3 -B ../src/puzzlemaker/tests/check_dense_bsp.py "$TMPDIR/dense.bsp"
                )
            fi ;;
        save|indicator_panels|laser|rail|piston|panel) "$TMPDIR/$test" "$data/scripts/editoritems.txt" ;;
        door)
            "$TMPDIR/$test" "$data/scripts/editoritems.txt" "$TMPDIR/coop.vmf" "$TMPDIR/stock.vmf"
            if [[ -f ../../game/bin/portal2.fgd && -d ../../game/sdk_content/maps/instances/p2editor ]]; then
                (
                    cd ../../game
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/stock.vmf"
                    test -s "$TMPDIR/stock.prt"
                    test ! -e "$TMPDIR/stock.lin"
                    python3 ../src/puzzlemaker/tests/check_embedding_hull.py --instances "$TMPDIR/stock.bsp"
                    python3 -B ../src/puzzlemaker/tests/check_peti_entrance.py "$TMPDIR/stock.bsp"
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/coop.vmf"
                    test -s "$TMPDIR/coop.prt"
                    test ! -e "$TMPDIR/coop.lin"
                    python3 - "$TMPDIR/coop.bsp" <<'PY'
import re, struct, sys
with open(sys.argv[1], "rb") as bsp:
    bsp.seek(8)  # LUMP_ENTITIES is first after the BSP signature and version.
    offset, size = struct.unpack("<II", bsp.read(8))
    bsp.seek(offset)
    entities = re.findall(rb"^\{\n(.*?)^\}", bsp.read(size), re.M | re.S)
spawns = [dict(re.findall(rb'^"([^"]+)" "([^"]*)"', ent, re.M))
          for ent in entities if b'"classname" "info_coop_spawn"' in ent]
if sorted((s[b"StartingTeam"], s[b"Enabled"]) for s in spawns) != [(b"2", b"1"), (b"3", b"1")]:
    raise SystemExit(f"Wrong co-op spawns {spawns}")
print("Both co-op teams have a single enabled spawn")
PY
                )
            fi ;;
        vmf)
            "$TMPDIR/$test" "$data/scripts/editoritems.txt" "$TMPDIR/full.vmf" "$TMPDIR/bomb.vmf" "$TMPDIR/checkmark.vmf"
            if [[ -f ../../game/bin/portal2.fgd && -d ../../game/sdk_content/maps/instances/p2editor ]]; then
                (
                    cd ../../game
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/full.vmf"
                    test -s "$TMPDIR/full.prt"
                    test ! -e "$TMPDIR/full.lin"
                    # The pedestal and its wire leave the room shell unchanged.
                    python3 ../src/puzzlemaker/tests/check_embedding_hull.py "$TMPDIR/full.bsp"
                    grep -aq 'doorexit1-counter' "$TMPDIR/full.bsp"
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/checkmark.vmf"
                    test -s "$TMPDIR/checkmark.prt"
                    test ! -e "$TMPDIR/checkmark.lin"
                    # The stock panel instance contains relays for both modes.
                    # Check the sender's actual proxy destinations as well.
                    grep -aqF '"IsTimer" "0"' "$TMPDIR/checkmark.bsp"
                    for relay in 1 2; do
                        grep -aqF $'indicator_panel9-proxy\x1bOnProxyRelay'"$relay" "$TMPDIR/checkmark.bsp"
                    done
                    for action in Check Uncheck; do
                        grep -aqF $'indicator_panel9-indicator_panel\x1b'"$action" "$TMPDIR/checkmark.bsp"
                    done
                    bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$TMPDIR/bomb.vmf"
                    test -s "$TMPDIR/bomb.prt"
                    test ! -e "$TMPDIR/bomb.lin"
                    grep -aq '"launchTarget" "paintdropper4-target"' "$TMPDIR/bomb.bsp"
                    grep -aq '"physicsSpeed" "392.173"' "$TMPDIR/bomb.bsp"
                    echo "Stock chamber instance assembly passed"
                )
            else
                echo "Skipping stock instance assembly (Portal 2 FGD or p2editor missing)"
            fi ;;
        frame)
            "$TMPDIR/$test" "$data/scripts/editoritems.txt" "$TMPDIR/frame.vmf" "$TMPDIR/notch.vmf"
            if [[ -f ../../game/bin/portal2.fgd && -d ../../game/sdk_content/maps/instances/p2editor ]]; then
                for map in "$TMPDIR/frame" "$TMPDIR/notch"; do
                    (
                        cd ../../game
                        bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$map.vmf"
                        test -s "$map.prt"
                        test ! -e "$map.lin"
                    )
                    options=()
                    if [[ $map == "$TMPDIR/frame" ]]; then options+=(--paired-panes); fi
                    python3 tests/check_frame_props.py "$map.vmf" "$map.bsp" "${options[@]}"
                done
            fi ;;
        barrier)
            "$TMPDIR/$test" "$data/scripts/editoritems.txt" "$TMPDIR/brushes.vmf"
            (
                cd ../../game
                bin/vbsp_linux -game "$PWD/portal2" "$TMPDIR/brushes.vmf"
                test -s "$TMPDIR/brushes.bsp"
                test ! -e "$TMPDIR/brushes.lin"
            ) ;;
        replay)
            "$TMPDIR/replay" "$data/scripts/editoritems.txt" --new "$TMPDIR/new.p2c" "$TMPDIR/new.vmf"
            "$TMPDIR/replay" "$data/scripts/editoritems.txt" "$TMPDIR/new.p2c" "$TMPDIR/read.p2c" "$TMPDIR/read.vmf"
            cmp "$TMPDIR/new.vmf" "$TMPDIR/read.vmf"
            python3 tests/compare_retail.py "$TMPDIR/new.p2c" "$TMPDIR/read.p2c"
            python3 tests/compare_retail.py "$TMPDIR/new.vmf" "$TMPDIR/read.vmf"
            # Private retail saves can be compared even if VMF export failed on the host.
            if [[ -n ${PETI_RETAIL_DIR:-} ]]; then
                for puzzle in "$PETI_RETAIL_DIR"/*.p2c; do
                    if [[ ! -f $puzzle ]]; then
                        echo "No P2C captures in $PETI_RETAIL_DIR" >&2
                        exit 1
                    fi
                    echo "Replaying ${puzzle##*/}"
                    "$TMPDIR/replay" "$data/scripts/editoritems.txt" "$puzzle" "$TMPDIR/read.p2c" "$TMPDIR/read.vmf"
                    python3 tests/compare_retail.py "$puzzle" "$TMPDIR/read.p2c"
                    if [[ -f ${puzzle%.p2c}.vmf ]]; then
                        python3 tests/compare_retail.py "${puzzle%.p2c}.vmf" "$TMPDIR/read.vmf"
                    else
                        echo "No reference VMF for ${puzzle##*/}, only P2C replay checked"
                    fi
                done
            fi ;;
        shell)
            map="$TMPDIR/chamber.vmf"
            "$TMPDIR/$test" "$map" "$TMPDIR/limit.vmf"
            (
                cd ../../game
                bin/vbsp_linux -entity_limit 1750 -game "$PWD/portal2" "$map"
                test ! -e "$TMPDIR/chamber.lin"
                bin/vvis_linux -game "$PWD/portal2" "$map"
                bin/vrad_linux -final -staticproppolys -staticproplighting -textureshadows -hdr -game "$PWD/portal2" "$map"
                test -s "$TMPDIR/chamber.bsp"
                # The editor writes below maps/puzzlemaker/<user>, while
                # instance references are relative to the maps directory.
                nested="$TMPDIR/maps/puzzlemaker/0"
                mkdir -p "$nested" "$TMPDIR/maps/instances/p2editor"
                cat > "$TMPDIR/maps/instances/p2editor/probe.vmf" <<'VMF'
world
{
    "id" "1"
    "classname" "worldspawn"
}
entity
{
    "id" "2"
    "classname" "info_target"
    "targetname" "peti_path_test"
    "origin" "192 192 32"
}
VMF
                cat "$map" - > "$nested/preview.vmf" <<'VMF'
entity
{
    "id" "22221"
    "classname" "func_instance"
    "file" "instances/p2editor/probe.vmf"
    "origin" "0 0 0"
}
VMF
                bin/vbsp_linux -game "$PWD/portal2" "$nested/preview.vmf"
                test ! -e "$nested/preview.lin"
                grep -aq 'peti_path_test' "$nested/preview.bsp"
                result=0
                bin/vbsp_linux -entity_limit 32 -game "$PWD/portal2" "$TMPDIR/limit.vmf" || result=$?
                if [[ $result != 2 ]]; then
                    echo "Expected VBSP entity limit code 2, got $result" >&2
                    exit 1
                fi
                echo "VBSP, VVIS, VRAD and VBSP entity limit code 2 passed"
            ) ;;
        assets)
            mapfile -d '' paths < <(find "$data"/{models,materials}/puzzlemaker -type f \( -name '*.3ds' -o -name '*.png' \) -print0)
            "$TMPDIR/$test" "${paths[@]}" ;;
    esac
done
