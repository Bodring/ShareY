# ShareY 1.0.0 on Windows · editor benchmarks

These measurements compare the [pre-optimization code](https://github.com/Bodring/ShareY/commit/ec6bc6aaea14ef7cf4a1ad4b9ce0e15e4d9e7804) with the changes included in 1.0.0. The tests used synthetic content on the same Windows 11 x64 PC with 16 logical processors. The resolutions were 3840 × 2160 and 7680 × 4320.

| Scenario | 4K before → after | 8K before → after |
| --- | ---: | ---: |
| Open a textured project, peak working set (MiB) | 156.8 → 71.2 | 591.0 → 247.6 |
| Open the same project (ms) | 90.72 → 77.55 | 339.37 → 283.34 |
| Drag an object, median delay (ms) | 14.49 → 2.50 | 29.40 → 1.84 |
| Drag an object, CPU (% of one logical core) | 99.4 → 28.6 | 99.0 → 19.6 |
| Drag an object, peak working set (MiB) | 81.3 → 81.1 | 271.0 → 270.8 |
| Save a mixed project (ms) | 183.99 → 54.84 | 736.32 → 213.31 |
| Save the mixed project, peak sampled private working set (MiB) | 74.7 → 45.3 | 307.3 → 169.0 |
| Prepare PNG with a rectangle and arrow (ms) | 38.30 → 21.40 | 161.81 → 87.76 |
| Prepare a plain bitmap without edits (ms) | 8.52 → 4.88 | 36.78 → 11.99 |
| Prepare a plain PNG without edits (ms) | 8.79 → 8.82 | 37.13 → 32.20 |

## How to read the results

The tests covered individual stages during development, before the final change to the version label. All entries are medians. Values depend on hardware and image content.

- [Opening](data/open.csv) used the same file for both versions. Filter for `mode=0` and `repeat=0`. Compare four `prior` runs with four `candidate` runs. The peak includes shared pages. The saving comes from temporary allocations during decoding. Resident memory after opening the textured 8K project was nearly unchanged at about 237 MiB.
- [Dragging at 4K](data/queue-4k.csv) and [8K](data/queue-8k.csv) used a 64-layer project with a visible toolbar. Filter for `project=1` and `rate=120`. Four runs per build each supplied 240 pointer positions over two seconds. The test measured from the latest input to completion of GDI drawing, excluding display scanout. CPU time per second divided by ten gives the percentage of one logical processor. The simpler 4K capture scene at 120 Hz rose from 11.4% to 13.3% of one logical core.
- [Saving](data/save.csv) used four runs per build with `mode=7`. A third of this image was noise, the rest simulated a user interface. The 8K file shrank from 38.31 to 37.61 MiB. With noise across the entire frame (`mode=6`), it grew from 108.23 to 109.67 MiB.
- [Clipboard preparation](data/clipboard-ipc.csv) used two processes, a synthetic frame, PNG level 1, and a private receiver. Filter for `mode=0` and `iteration>0`. Scene 0 has no edits, scene 1 has two annotations. There were six warm runs per build. The timings cover preparation and interprocess transfer, excluding screen capture, disk I/O, Windows clipboard contention and paste in the receiving app. Preparing the plain bitmap sooner used about 7–8% more combined CPU cycles in the unedited scene.

The datasets use `base` and `final` for the input and clipboard tests and `base` and `verified` for project saves. Byte counts use 1 MiB = 1,048,576 bytes.
