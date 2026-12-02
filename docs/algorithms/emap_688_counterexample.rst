:orphan:

A lost output in eMap half-adder ordering
=========================================

The compact trial (197 additions, 67 deletions) tried ordinary gates first,
restored a match when replacement missed timing, and charged a whole cell
while either pin was live. A final pass could remove a dangling cell for a
cheaper feasible cover. The trial reused upstream's tuple ordering.
On four six-input circuits the exporter tied missing primary output (PO)
drivers to zero.

Exhaustive evaluation used the source AIGs and the bound GENLIB equations.
PO indices start at zero. Each reduction has one PO. Truth tables use the
first PI as the least significant input bit. The original fixtures are under
``minimality-experiment/witnesses/compact-<circuit>/original.{graph,genlib,params}``.

===================  ==================  ==================  ==================  ====================
Circuit              Wrong original POs  Reduced PIs / ANDs  Source and core     Compact and upstream
===================  ==================  ==================  ==================  ====================
dense-3947           8                   3 / 6               0x40                0x00
dense-5385           0                   3 / 20              0x50                0x00
dense-5476           0, 1, 2             2 / 8               0x6                 0x0
indirect-mixed-3693  1, 3, 4, 5, 7       6 / 6               0x00000000ffffffff  0x0000000000000000
===================  ==================  ==================  ==================  ====================

**Dense-3947** has the fewest PIs and ANDs combined among these reductions.
With PIs ``a,b,c``, nodes 4 through 9 are ``b&c``, ``!b&!c``, ``!4&!5``,
``!a&4``, ``!4&!6`` and ``6&!4``. Node 7 drives the PO. Candidate half adders
(4,6) and (5,9) share inputs ``b,c``. Pins 0 and 1 implement NAND (C) and
XNOR (S). The ordinary cells are INV and NOR. The reduction uses delay
initialization, multi-output matching, no match alternatives or explicit timing
constraints, and zero area-flow, exact-area and switching rounds.

While visiting node 7, the compact walk follows the synthetic dependency
from 4 to 6. From 6 it visits fanin 5, follows the second dependency to 9 and
re-enters the active node 6. The walk returns false. Its caller continues
with order ``0 1 2 3 4``. Node 7 has phase references ``(1,0)`` and no gate.
All four candidate roots have clear HA flags before and after recovery.
Export reads the missing ``old2new[7][0]``, which value-initializes to zero.
The failure precedes any ordinary replacement or saved-match restoration.
`Inherited dependency walk <https://github.com/lsils/mockturtle/blob/a3f817de4005ee6ae12b4dd1ffcf4a4f910691d7/include/mockturtle/algorithms/emap.hpp#L5553-L5563>`_ ·
`PO traversal <https://github.com/lsils/mockturtle/blob/a3f817de4005ee6ae12b4dd1ffcf4a4f910691d7/include/mockturtle/algorithms/emap.hpp#L5096-L5101>`_ ·
`Block export <https://github.com/lsils/mockturtle/blob/a3f817de4005ee6ae12b4dd1ffcf4a4f910691d7/include/mockturtle/algorithms/emap.hpp#L4382-L4401>`_

The core visits an ancestor pair from its higher member through real fanins,
so the order includes the PO driver after its inputs. Dense-3947 exports
``!a & b & c`` using two NORs and three inverters, area 9.75.
`Core traversal <../../include/mockturtle/algorithms/emap.hpp#L5132-L5146>`_ ·
`Dense-3947 regression and GENLIB <../../test/algorithms/emap.cpp#L1144-L1164>`_

**Dense-5476** also checks a live physical HA pin. It uses area-oriented
initialization with the same zero-round schedule. Compact orders only the
constant and the two PIs. On the core, the selected pair (4,10) binds
``!4`` to C (NAND, pin 0) and ``!10`` to S (XOR, pin 1). Only S drives
the PO. Final dangling-cell cleanup tries an ordinary match at node 10
and retains the HA, area 1.6, with pin fanouts ``(0,1)``.
Reversing the two GENLIB output declarations moves S to pin 0 and preserves
the core's ``0x6`` and compact's ``0x0``. Both declarations use input order
``a,b``. `Dense-5476 regression and GENLIB <../../test/algorithms/emap.cpp#L1166-L1199>`_

Replay
------

From the preview checkout, set ``COMPACT_PATCH`` to the absolute path of the
archived ``trials/compact.patch`` (SHA-256
``018cf6397428e0721ca04fd4635dd124e8e98ea705aee4255ab9e14ec16c9a18``).
This Bash recipe compiles the same Catch case and physical-pin checker against
both headers. It selects only that case so older headers can compile it.

.. code-block:: bash

   scratch=$(mktemp -d)
   mkdir "$scratch/compact"
   git archive a3f817de4005ee6ae12b4dd1ffcf4a4f910691d7 include | tar -x -C "$scratch/compact"
   (cd "$scratch/compact" && git apply --whitespace=error-all "$COMPACT_PATCH")
   awk '/^TEST_CASE/{keep = /\[emap_ha_order\]/} /^namespace$/{keep=1}
        /^#include/ || /^using namespace/ || keep' test/algorithms/emap.cpp > "$scratch/ha.cpp"
   includes=()
   for dir in lib/*/; do includes+=(-isystem "$dir"); done
   build_ha() {
     "${CXX:-c++}" -std=c++17 -O0 -UNDEBUG -DFMT_HEADER_ONLY=1 -DDISABLE_NAUTY \
       -DCATCH_CONFIG_NO_POSIX_SIGNALS -Itest/catch2 -isystem "$1/include" "${includes[@]}" \
       "$scratch/ha.cpp" test/test.cpp -pthread -o "$2"
   }
   build_ha . "$scratch/core-test"
   build_ha "$scratch/compact" "$scratch/compact-test"
   "$scratch/core-test" '[emap_ha_order]'     # 81 assertions pass
   "$scratch/compact-test" '[emap_ha_order]'  # both truth comparisons and both bindings fail
