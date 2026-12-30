# ADOFAI V3 Android builds

This repository contains the GitHub-hosted Unity workflows. The game project, Mod loader, LFS assets, and reference debug signing key stay in the private source repository. Each build checks out an exact source commit with a read-only deploy key. No phone checkout is needed.

## Build a Development APK

On the public repository, open **Actions → Android V3 APKs → Run workflow** on `main`. The default `both` selection builds each variant in a separate job, with one job running at a time. Select a single variant when you only need one APK.

| Variant | Private source branch | Game version | Mod loader |
| --- | --- | --- | --- |
| `mobile-v3` | `android/mobile-v3` | 3.4.2 | Standard Android build |
| `umm-v3` | `umm/android-il2cpp` | 3.4.2 | Android UMM 0.34.2 with AOT and Harmony validation |

The UMM build uses the numeric game version for Unity and Android so mods can parse it with `System.Version`. The in-game label appends `-mobile.2-umm-test`. The Android version code still increases with each build.

The default source commits are pinned in the workflow. To build a newer commit for a variant, provide its full private commit SHA. The corresponding `newver/ANDROID-CHANGES.md` inventory must match the commit. When adopting a new game or UMM release, update the workflow's version checks alongside the source pins.

Both jobs verify the APK's package, version, reference debug signature, icons, ARM64 libraries, and alignment before uploading it. They use the same package ID and reference debug signature. Installing one variant over the other replaces the app. Back up your data before switching variants.

The APK and its verification report are uploaded as `ADOFAI-mobile-v3-<run>` and `ADOFAI-umm-v3-<run>` with the default prefix. APK artifacts are kept for 14 days and may be publicly visible. The separate **Hosted UMM debug and regression** workflow runs the UMM compatibility and ARM64 regression suites. Its Windows compatibility tests audit the complete pinned Win32 metadata inventory and upload a per-declaration coverage report. API registration, host execution, Unity IL2CPP execution, and Android device validation are reported separately.

## Actions secrets

The repository uses `PRIVATE_SOURCE_DEPLOY_KEY` for private source access and `UNITY_EMAIL` plus `UNITY_PASSWORD` for Unity activation. The reference signing key is read from the private checkout. Neither that key nor its contents are added to this repository.

The UMM source default is d566978933af562136c786215de72f7e89fb118a on umm/android-il2cpp. It includes application-local keyboard replay, cursor and bitmap operations, IP Helper backed by Android network information, message queues and message-only windows, combined waits, timers and bounded A/W window text. The source includes kernel handle queries and duplication with access rights, inheritance, protected closing and shared file offsets, and preserves SafeFileHandle disposal and ownership transfer through the Mod loader. Character classification includes GetStringTypeA/W, GetStringTypeExA/W and four A/W character predicates, checked against 15,806 Windows vectors, all 65,536 UTF-16 code units and 467 locale mappings. The latest changes preserve COM apartment, context token, message queue and inet_ntoa buffer state across native callbacks, release state on native thread exit, and retain shared MTA factories until their apartment ends. Native-thread TLS slots and last-error storage and equivalent short and long RainingKeys guards have regression coverage. FLS adds four native-backed exports with callback cleanup, cross-thread release, bucket allocation, exhaustion and reuse. Static imports and dynamic resolution accept typed callback delegates and preserve them during each call. Primary thread-to-fiber conversion and conversion back preserve caller data, FLS values and exit-callback state, with native Windows coverage for invalid flags and native-thread isolation. Waitable timers deliver completion APCs to their setting native thread through alertable sleep, object waits and message waits, with cancellation, rearming, thread exit and callback ordering covered by native Windows captures. Local and global atoms preserve names, references, size limits and output-buffer errors. Character conversion supports UTF-8, Symbol and 17 single-byte code pages through pointer, array, UTF-16 string and StringBuilder calls, including partial writes and default-character state. Local host tests compare 590 atom-table, 3,946 character-conversion, 143 desktop, 142 IP Helper, 78 message, 556 synchronization, 90 thread-local, 78 fiber-local, 68 primary fiber, 366 native-thread state and 231 COM activation and publication vectors with independent native Windows captures, and exercise 2,048 keyboard translation values. FLS compares another 176 captured rows across 24 isolated processes. One unreadable timer due-time pointer produces a Windows access violation, and Android reports ERROR_NOACCESS (998). Hosted regression and APK results retain the exact private source commit in their diagnostics. Additional Windows API coverage and current Android device verification remain in progress.
