# ShareY 1.0.0 and ShareX 22.5.0 on Windows

**English** · [Русский](windows-comparison.ru.md) · [Back to ShareY](../../README.md)

We tested the official Windows x64 portable releases of [ShareY](https://github.com/Bodring/ShareY/releases/tag/v1.0.0) and [ShareX](https://github.com/ShareX/ShareX/releases/tag/v22.5.0) on 30 December 2026. Each machine ran both apps, one at a time. ShareY reached the tray sooner and used less private RAM in all 16 pairs. ShareX opened its main window sooner in all 16 pairs.

## Results

Times and memory are medians, with the full range in parentheses. The last column compares ShareY with ShareX. A minus sign means less time, memory or storage.

| Measurement | ShareY | ShareX | Change |
| :--- | ---: | ---: | ---: |
| Launch to tray icon, ms | 56.42 (51.21–60.67) | 883.53 (818.76–961.96) | −93.6% |
| Private RAM in the tray, MiB | 3.19 (3.16–3.33) | 70.02 (65.54–76.75) | −95.4% |
| Total working set in the tray, MiB | 21.43 (21.39–21.57) | 177.60 (173.59–184.54) | −87.9% |
| Private commit in the tray, MiB | 19.51 (19.48–19.65) | 81.67 (75.91–88.04) | −76.1% |
| Open main window by command, ms | 226.46 (198.01–255.70) | 191.42 (166.69–222.11) | +18.3% |
| Private RAM with window open, MiB | 8.89 (8.70–9.04) | 78.18 (67.59–90.26) | −88.6% |
| Extracted files, MiB | 49.91 | 516.67 | −90.3% |
| ZIP download, MiB | 18.87 | 221.81 | −91.5% |

**Why are there two timings?** [ShareY defers creating the main interface](../../preview/Program.cs) when launched in the tray. In these tests it saved 827 ms on startup. The separate command to show the window took 35 ms longer. These measurements cover startup and activation only. They do not predict capture, OCR, editing or encoding speed.

**Why does the size differ?** We counted every extracted file before first launch, including FFmpeg, languages and licences. ShareX ships a .NET runtime and OCR models. ShareY relies on the system’s .NET Framework 4.8 and [Windows OCR](../../src/GalleryWorker.cpp). The two products offer different features and bundle different dependencies. The figures exclude shared system components, NTFS allocation overhead and user data. [File counts, byte sizes, versions, links and SHA-256](bench/results/packages.csv)

## Two separate machines

Both GitHub-hosted runners used Windows Server 2025 Datacenter x64, build 26100, image `20261213.340.1`, with four logical processors and about 16 GiB of RAM each. Each cell shows the **ShareY / ShareX** medians from eight pairs on that runner.

| Runner | Time to tray, ms | Private RAM in tray, MiB | Window command, ms | Private RAM with window, MiB |
| :--- | ---: | ---: | ---: | ---: |
| [A · Intel Xeon Platinum 8573C](bench/results/machine-A.json) | 59.67 / 938.57 | 3.19 / 76.27 | 249.39 / 210.05 | 8.90 / 89.98 |
| [B · AMD EPYC 9V74](bench/results/machine-B.json) | 53.39 / 834.16 | 3.19 / 65.78 | 201.87 / 173.53 | 8.88 / 67.84 |

The runners used clean profiles and no capture history. Results can vary with hardware, Windows version, background tasks, profiles and cache state. A new launch into the tray does not measure memory after closing the gallery or editor.

## Test procedure

1. **Prepare each machine.** Download both ZIPs, verify their hashes and extract each once. Keep the portable profiles across runs. For ShareX set `ShowStartScreen`, `ShowIconPackPrompt` and `AutoCheckUpdate` to `false`. Leave default hotkey settings in place. ShareY starts with global shortcuts off. ShareX’s `-nohotkeys` suppresses the hotkey warning.
2. **Alternate the order.** Record a warm-up pair on each runner and exclude it from the results. Then run eight pairs per runner, reversing the order each time. A starts its first measured pair with ShareY, B with ShareX. Wait for clean exit and pause 600 ms between launches. All 16 measured pairs completed.
3. **Start in the tray.** Launch `ShareY.exe --tray` or [`ShareX.exe -silent -nohotkeys`](https://getsharex.com/docs/command-line-arguments). Time from immediately before `Process.Start()` until Windows reports a nonempty [tray icon rectangle](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyicongetrect) and its owner in that process answers `WM_NULL`. The CSV stores this as `TrayMs`. `HostMs` records the earlier response from the owner alone.
4. **Measure memory.** At 8, 9 and 10 seconds after launch, check that the main window is absent. Sum the [memory counters](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex2) for the app and its live descendants. In this run each sample contained one process. Private RAM counts resident pages exclusive to that process. The total working set includes shared pages. Private commit can include memory outside RAM. `CpuMs` is cumulative CPU time, not CPU utilization.
5. **Show the window.** Start `ShareY.exe --capture` (opens the Capture page) or `ShareX.exe -OpenMainWindow`. Measure from the second launch until the original process has a visible app window at least 500 × 250 pixels that replies to `WM_NULL`. This includes command dispatch and does not time a tray click or the last pixel painted. After the command exits, wait three seconds and sample private RAM again.
6. **Aggregate.** Take the median of the three tray samples for each launch, then the median across the 16 launches per app. Count timings and open-window memory once per launch. Compute percentages as `(ShareY / ShareX − 1) × 100` before rounding. One MiB equals 1,048,576 bytes.

## Verify or repeat

[Raw CSV A](bench/results/measurements-A.csv) · [Raw CSV B](bench/results/measurements-B.csv) · [Run and artifact hashes](bench/results/workflow.json) · [GitHub Actions run](https://github.com/Bodring/ShareY/actions/runs/52783041311)

From the repository root, use Python 3.10 or later with no extra packages to [recalculate the tables](bench/summary.py). Pair 0 stays in the CSV for inspection.

```sh
python docs/1.0.0/bench/summary.py
```

To collect new data, run [Windows portable comparison](../../.github/workflows/compare-windows.yml) in GitHub Actions on fresh hosted Windows desktops. The [runner script](bench/compare.ps1) and [Windows observer](bench/WindowsTray.cs) are restricted to this environment to keep personal profiles separate. Extract the two artifacts into folders A and B and run the following command.

```sh
python docs/1.0.0/bench/summary.py --a A --b B
```

[Separate 4K and 8K editor tests](performance.md) · [Earlier preview test with a different startup criterion](../performance/README.md)
