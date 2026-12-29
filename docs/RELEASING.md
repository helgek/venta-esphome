# Publish a version

## Once

Add the repository secret `VENTA_CHECK_DATA` under Settings > Secrets and variables > Actions. The value comes from a backup of an AH510 with 1.0.0.6 (why: [Make an installation file](DEVELOPMENT.md#make-an-installation-file)):

```sh
tools/package.py --original my-backup.bin --print-check-data
```

## Each version

1. The version ran on a device: 30 minutes, 24 hours, then several days permanently.
2. Update [`TEST_STATUS.md`](TEST_STATUS.md), the device chapter in `site/build.py` and [`CHANGELOG.md`](../CHANGELOG.md). The changelog needs a section `## [1.2.3]`.
3. Start **Actions > Release** with the version number.

The workflow tests, builds, makes the installation files of both firmwares, adds them to `site/firmware`, writes `site/release.json`, creates the release and updates the project page. The installation page then offers the new file.

4. Install the published file on a device through the installation page, before you announce it.

The first files (1.0.1, diagnostic firmware 1.0.1) were built from this source with `tools/build.sh` and `tools/build_diagnostic.sh` and added by hand before the project was published on 27 December 2026, so there is no GitHub release for them. The next version uses the workflow.

From 1.1.0 on, people who use [updates from ESPHome](UPDATES.md) build from `main`. Merge changes to `esphome/` only after they have run on a device.

Every push to `main` that changes `site/` or `esphome/web/` updates the public project page right away.

To withdraw a version, set `site/release.json` back to the previous content, or to `null`.

## Analysis template

`analysis-template/` is the content of the repository [`venta-esphome-analysis`](https://github.com/helgek/venta-esphome-analysis), which is marked as a template there (Settings > General > Template repository). Change it here first, then copy it over.

When somebody invites you to a private copy, treat its files as foreign: use the tools of your own checkout with `tools/analyse.py --ghidra <folder> --file <backup>`, run nothing from the copy, and read its `CLAUDE.md` before you start Claude in it. Keep the program of Venta out of this repository.
