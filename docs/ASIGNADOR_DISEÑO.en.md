# Allocator for small and medium blocks

Design of 2026-12-07 (asked by jefe-dash). It covers two problems: the memory Tachyon keeps in nearly empty slabs, and
the blocks of 129 B to 2 KB, which went to the exec pool. Two approaches were tried: A was dropped, and B is the one
that is done. [Español](ASIGNADOR_DISEÑO.md)

## Before

- **Up to 128 B**: 16 classes, 8 bytes apart. Each class has one global free list, which is a stack. Blocks come
  from Dash's own slabs: the first has 16 blocks, and each next one twice as many, up to 4 KB. Blocks have no
  header, and a block does not know its slab.
- **From 129 B to 1 KB**: they go to the exec pool, in 4 KB puddles. On 3.1, `AllocPooled` and `FreePooled` walk
  the pool's list of puddles on every call: 2000 cycles or more on a 68000.
- **`mem_trim`** gives back the slabs whose blocks are all free. It finds each free block's slab with a table by
  4 KB page (#260).

## The problem as measured (Tachyon on Linux, YouTube search and the wheel, at 60 s)

| | |
|---|---|
| Slabs of small blocks | 28,999 (82.5 MB) |
| Free inside them | 46.2 MB (56 %) |
| With 10 % or less live | 2,883 (8 MB) |
| With half or less live | 16,146 (47.8 MB) |

The free lists are stacks and ignore which slab a block comes from. So long-lived and short-lived objects end up
mixed in the same slabs, and one live block is enough to keep a slab from going back to the system.

## Approach A, dropped: aligned slabs with their own count

Each slab has a fixed size and starts at an address that is a multiple of it. So a block's slab is
`b & ~(size - 1)`. Each slab keeps its own free list and count. On free, a slab that empties goes back to the system
at once; on get, the fullest slabs are used first.

It was written in full (local branch `asignador-a`) and measured with `tools/bench.py`, cycle-exact:

| | A500 | A1200 |
|---|---|---|
| `struct_new_field` | +18.4 % | +17.3 % |
| `array_literal_new` | +15.5 % | +16.5 % |
| `nested_struct_new` | +7.5 % | +6.5 % |
| `mem_medium_1000` | -6 % | |

- **Freeing goes from about 50 cycles to about 140.** It must find the class, read the mask, touch the header, count
  and compare. Getting goes from about 60 to about 85.
- **With a fixed mask and a countdown it would still be 5-7 % slower.** Any per-slab count on free makes it dearer,
  and the limit was 1-2 %.
- **On an A500 with no Fast RAM and fragmented memory, aligning failed.** It asked `AllocMem` for twice the size to
  find room, but the holes were smaller than that. The program ran out of memory and a list came out empty. The fix
  would have been to look for an aligned hole in exec's memory list, inside `Forbid`.

## Approach B, the one done: get and free as before, and `mem_trim` sorts

**Getting and freeing do not change.** The global stacks per class stay, with the same instructions.

**Medium classes.** From 129 B to 2 KB there are 16 more classes, four per power of two: 160, 192, 224, 256, 320...
2048. They use the same lists as the small ones.
- Their slabs start with 4 blocks and double up to 4 KB (8 KB with 2 KB blocks).
- They are handed out cleared, like the pool's.
- Anything over 2 KB stays in the pool.
- With little memory at the start (under 1.5 MB, an A500), medium blocks stay in the pool, as before.
- Freeing a medium block is a separate function, not inline. Inline, `_dash_obj_free` saved one more register on
  every call, which made `struct_new_field` 5 % slower.

**`mem_trim` sorts the lists.** It already counted each slab's free blocks. Now it also:
1. Gives back the empty slabs, as before.
2. In the classes that have nearly empty slabs (25 % live or less), rebuilds the list. First go the blocks of the
   slabs with half or more live, then those of the rest.
3. The blocks of the nearly empty slabs go to a **reserve**. The reserve is used only when the list and the last
   slab have nothing, before asking for a new slab.

So new objects fill the full slabs and the nearly empty ones get none. When their last few objects die, they empty
and the next `mem_trim` gives them back.

It walks the free blocks twice at most, and the second time only in the classes to sort.

**What it does not do.** It only helps programs that call `mem_trim`, as Tachyon does every 2 s. It does not move
live objects: long-lived ones already spread over many slabs stay there.

## Fixed memory

| | Before | Approach B |
|---|---|---|
| Small classes, worst case (all 16 used) | 17 KB | 17 KB |
| Medium classes, worst case (all 16 used) | in the pool | 49 KB (4 blocks of each class) |
| A500 with under 1.5 MB | | medium blocks in the pool: 17 KB |
| Slab header | 16 B | 16 B (24 with 64-bit pointers) |

## Measurements

`tools/bench.py`, cycle-exact, main against approach B:

| | A500 | A1200 |
|---|---|---|
| `struct_new_field` | +0.6 % | -2.1 % |
| `array_literal_new` | -1.0 % | +0.3 % |
| `nested_struct_new` | -1.1 % | -1.8 % |
| `string_concat_int` | 0.0 % | +0.6 % |
| `string_return` | -0.7 % | -2.2 % |
| `string_chars_26` | +3.1 % | 0.0 % |
| `mem_medium_1000` (new) | -6.8 % | -5.7 % |
| `mem_trim_2000` | -4.2 % | -3.4 % |

- `string_chars_26` goes up 3 % only on the A500 and does not change on the A1200. Other benchmarks that do not
  allocate move as much on the A500 (`for_each_10`, +2.1 %).
- **Test with nearly empty slabs** (`tests/test_mem_trim_reserva.dash`, A1200): `mem_trim` gives back 190,800 bytes,
  against 93,104 on main.
- **Tachyon on Linux** (YouTube search, the wheel and back to the home page): no difference shows. One run differs
  from the next more than the two allocators differ (68 to 155 MB in small slabs). There, the goal of lowering the
  MB kept is not met.
- **Finding in Tachyon**: after going back to the home page, at 90 s there were still 26 to 88 MB in **completely
  empty** slabs, which `mem_trim` would have given back. Tachyon calls `mem_trim` from `tic`, and `tic` only runs when
  a timer is set; an idle page sets none. That is the most likely cause, but it has not been checked. The fix
  belongs in Tachyon: one last `tic` when it goes idle.

## Tests

- `tests/test_mem_trim_reserva.dash` (new) and `dashc/tests/memoria_reserva.dash`.
- `test_mem_trim` and `test_mem_trim_parcial`, with `--memcheck`, on the A500 and A1200 and by both paths.
- `tests/runtime/host_harness.c`: the runtime on the PC, also with AddressSanitizer.
- `python3 tests/run_tests.py`.
