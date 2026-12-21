# ADOFAI V3 Android Mod compatibility build

This public repository contains the GitHub-hosted Unity build entry point. The Unity project, Android Mod loader, compatibility source, LFS assets, and signing key stay in the private `HitMargin/ADOFAI-Test-Decompile-Recover` repository. The workflow checks out one exact private commit with a read-only deploy key and does not commit private source into this public repository.

The hosted Unity job builds an Android ARM64 Development APK, validates the Android GDI+ and file-picker packages and the JipperOverlayer and PlanetTweaks host-binding fixes, then uploads the APK as a GitHub Actions artifact. Artifacts attached to runs in a public repository may be visible to anyone who can view the run.

## Required Actions secrets

`PRIVATE_SOURCE_DEPLOY_KEY` is installed automatically for read-only access to the private source repository. Unity hosted activation uses repository secrets named `UNITY_EMAIL` and `UNITY_PASSWORD`. GitHub does not expose the values stored by the private repository to this public repository.

Open **Actions → Public hosted ADOFAI Android Mod build → Run workflow**. The default private commit is pinned in the workflow and UMM is rebuilt from that revision by default. Choose the artifact name and run the workflow on GitHub-hosted Ubuntu. The APK is retained for 14 days.

The source `debug.keystore` is read from the private checkout and is never added to this public repository.
