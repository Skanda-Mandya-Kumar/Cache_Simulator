# Cache Simulator — Configurable C++17 Cache and MSHR Model

## Motivation
While building my processor simulator, I realized that understanding the pipeline alone was not enough. A cache miss can change the entire execution schedule. I wanted a small standalone project where I could change the cache geometry and replacement algorithm, follow each request, and understand why a cache behaves differently for different access patterns. I deliberately kept the implementation small enough to study without needing a full CPU simulator.

## Problem statement
How do cache capacity, associativity, line size, replacement policy and outstanding miss capacity influence hit rate and memory response time? A cache that allocates a line immediately on a miss cannot accurately represent outstanding requests. This model delays allocation until a scheduled fill, merges requests to the same block and applies backpressure when MSHRs are full.

## Architecture
```mermaid
flowchart TD
 T[Timestamped address trace] --> D[Decode block, set, tag, offset]
 D --> C[Search selected set]
 C -->|Hit| R[Complete after hit latency]
 C -->|Miss| M{Outstanding block?}
 M -->|Yes| J[Merge consumer]
 M -->|No| F{MSHR available?}
 F -->|No| W[Advance to next fill and retry]
 W --> C
 F -->|Yes| E[Allocate MSHR and schedule memory event]
 E --> B[Memory response]
 B --> P[Select invalid way or replacement victim]
 P --> I[Install tag and wake consumers]
 J --> I
```

## Build and run
Requires a C++17 compiler and CMake 3.16 or newer. No third-party libraries.

```bash
git clone https://github.com/Skanda-Mandya-Kumar/Cache_Simulator.git
cd Cache_Simulator
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/cache_sim --help
./build/cache_sim --sets 64 --ways 4 --line-size 64 --policy lru --mshrs 8 --trace traces/example.txt
```

Without a trace, the simulator generates a repeating sequence of 16 cache blocks.

| Option | Default | Meaning |
|---|---:|---|
| --sets | 64 | Number of sets, power of two |
| --ways | 4 | Associativity, positive integer |
| --line-size | 64 | Bytes per line, power of two |
| --capacity | derived | Total data capacity in bytes |
| --lines | derived | Total cache lines |
| --policy | lru | lru, fifo, lifo, lfu, random |
| --mshrs | 8 | Maximum unique outstanding misses |
| --hit | 1 | Hit lookup latency in cycles |
| --memory | 100 | Additional memory service cycles |
| --seed | 42 | Random replacement seed |
| --count | 64 | Generated accesses |
| --trace | none | Text file containing cycle and byte address |

Capacity = sets × ways × line size. Total lines = sets × ways. Capacity and lines can derive sets; explicitly supplied geometry must agree. Capacity is limited to 1 GiB. Addresses are 32-bit byte addresses.

```bash
# Direct mapped, 4 KiB
./build/cache_sim --capacity 4096 --ways 1 --policy fifo
# Fully associative, 16 lines
./build/cache_sim --sets 1 --ways 16 --policy lfu
# Compare policies with identical trace and geometry
for p in lru fifo lifo lfu random; do
  ./build/cache_sim --sets 1 --ways 4 --policy "$p" --trace traces/example.txt
done
```

## Address decoding
For address A, line size B, sets S:
- block = A / B
- set = block % S
- tag = block / S
- offset = A % B

For 0x12345678, 64-byte lines and 64 sets, the offset is 56, set is 25, tag is 0x12345. A 4-way cache searches four valid tags in set 25. The offset selects a byte in a real data array; this timing model stores tags only.

## Data structures and algorithms
| Structure | C++ representation | Why |
|---|---|---|
| Configuration | Config struct | Groups runtime parameters |
| Address | Address struct | Groups decoded fields |
| Cache line | Line struct | Valid bit, tag, insertion/use timestamps, frequency |
| Cache array | vector<vector<Line>> | Indexed sets, configurable ways |
| MSHR table | unordered_map<uint32_t, Miss> | Average O(1) lookup by block number |
| Waiting consumers | vector<uint64_t> | Multiple requests share one fill |
| Completion events | priority_queue with greater comparator | Earliest ready cycle first, O(log M) insertion/removal |
| Arrival history | vector<uint64_t> | Index by request ID for latency accounting |
| Random replacement | mt19937 | Reproducible pseudorandom choices |

Selecting a set is O(1); scanning W ways is O(W). Real hardware may compare ways in parallel. The simulator's software complexity is not a hardware timing estimate.

### Replacement policies
Always select an invalid way before evicting a valid line. On a fill, insertion and last-used timestamps receive the next logical counter value and frequency starts at one. On a hit, update last-used and increment frequency.
- LRU: minimum last-used timestamp.
- FIFO: minimum insertion timestamp, unaffected by hits.
- LIFO: maximum insertion timestamp.
- LFU: minimum frequency; ties broken by LRU.
- Random: uniform selection among ways using the configured seed.

The logical timestamp counter is separate from simulation time. LRU does not inherently require a counter: a linked list is another implementation. Here timestamps keep the code compact and reuse the same metadata across policies. Counter overflow is not modeled.

Example: a two-way set receives A, B, A, C, with each fill completed before the next access. LRU and LFU evict B, FIFO evicts A, LIFO evicts B. Random chooses either valid way.

## MSHRs and delayed allocation
An MSHR holds a block number, ready cycle and vector of waiting request IDs. A miss checks the table before allocating. Requests to the same block merge even when all MSHRs are occupied. A new unique miss with a full table waits for the earliest completion and retries. A cache line is installed only when its fill event is processed.

Example with one MSHR, hit latency 1 and memory latency 10:
| Arrival | Address | Behavior |
|---:|---|---|
| 0 | 0x0 | Allocate, fill at 11 |
| 1 | 0x4 | Merge into same 64-byte block, complete at 11 |
| 2 | 0x40 | Wait until 11, allocate, fill at 22 |

Expected: 3 misses, 1 merge, 2 memory requests, 9 MSHR stall cycles, final completion cycle 22. These are analytical expectations and are encoded in directed tests.

## Trace format
Whitespace-separated cycle and address, with optional # comments. Cycles are nondecreasing decimal integers; addresses may be decimal or 0x-prefixed hexadecimal. Each row is a read-like demand access.
```text
0 0x1000
1 0x1004
2 0x2000
```

## Statistics
Hits and misses count requests at successful admission (after any MSHR backpressure). Merged misses are included in misses. Memory requests count unique allocated MSHRs. Evictions count valid victims. Mean response cycles includes time from original arrival to completion, including backpressure. MSHR stall cycles counts time the trace admission is blocked. Cycles is the final modeled completion time. Hit rate = hits / (hits + misses). After draining, completed = hits + misses and misses = merged + memory requests.

## Source walkthrough
- include/config.hpp: validate geometry and decode addresses.
- include/cache.hpp: construct sets, search valid tags, update metadata and choose victims.
- include/mshr.hpp: merge or allocate bounded outstanding misses.
- include/simulator.hpp: process events, retry blocked requests, fill cache and account latency.
- src/main.cpp: parse command line and trace, print statistics.
- tests/test.cpp: directed policy, address and MSHR tests.

## Scope and limitations
This is a single-level, read-only, tag-and-timing simulator, not an RTL cache or functional data store. Main memory is represented by fixed-latency completion events. No byte arrays, dirty writebacks, L2, TLB, DRAM banks, coherence, bandwidth arbitration or CPU pipeline are modeled. Independent misses may overlap, and the input is admitted in trace order with head-of-line blocking on a full MSHR table. Hits have fixed latency and no port contention. Same-cycle events are processed before incoming accesses; tied fills use block-number order. The model is educational, not calibrated against silicon.

## Validation
Directed tests cover all five replacement policies, address decoding, delayed fills, coalescing and full-MSHR backpressure. GitHub Actions builds the C++ targets, runs CTest and replays the example trace. Test results should be checked in the Actions tab; this document does not claim measured hardware performance.
