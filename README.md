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

The UMM source default is `834090c7a1d7ddf1e0eb0376f3b3fedf37ac8ce3` on `umm/android-il2cpp`. It adds application-registered in-process COM factories, native IUnknown and IClassFactory dispatch, and apartment lifetime regressions captured from independent Windows native executables. Host-only concurrency and reentry checks are reported separately. Cross-apartment marshaling, installed Windows COM services, and the remaining Windows API gaps continue to be tracked in the source compatibility document. Full Windows API compatibility and Android runtime verification are still incomplete.
