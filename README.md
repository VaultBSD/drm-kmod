# drm-kmod

The DRM drivers ported from Linux to FreeBSD using *linuxkpi*.

## Installing from sources

### Requirements

You need to have the sources of FreeBSD kernel available and they MUST
correspond to the installed version of FreeBSD.

There are several ways to get them:
* by using the FreeBSD installer
* by using the `FreeBSD-src-sys` package if you use PkgBase
* by cloning the Git repository from https://git.FreeBSD.org/src.git or any mirror

By default, Makefiles expect the sources of the kernel to be in `/usr/src/sys`.
The installer and the PkgBase package will install them in that directory. If
you clone from Git, you can set `SYSDIR=/path/to/FreeBSD/src/sys` on the
make(1) command line or in the environment when compiling the drivers and their
firmwares.

### Building

```sh
make -j12 DEBUG_FLAGS=-g SYSDIR=/usr/src/sys
```

As stated in the requirements section, set `SYSDIR` to the location where you
put the FreeBSD kernel sources. The example above shows the default value.

### Installing

```sh
sudo make install DEBUG_FLAGS=-g SYSDIR=/usr/src/sys KMODDIR=/boot/modules
```

As stated in the requirements section, set `SYSDIR` to the location where you
put the FreeBSD kernel sources. The example above shows the default value.

Likewise, set `KMODDIR` to the location of the kernel you want to install the
drivers for. The example above shows the default value which is the global
directory, used by all installed kernels

> [!IMPORTANT]
> The DRM drivers MUST be compiled against the kernel sources corresponding to
> the installed kernel you want to use them with.

### GPU firmwares

DRM drivers depend on binary firmwares. They are maintained in a separate Git
repository at https://github.com/freebsd/drm-kmod-firmware.

The binary firmwares are packaged into kernel modules and loaded automatically
by the DRM drivers when needed.

The kernel modules can be compiled by following the same instructions as the
DRM drivers. The same constraint applies: use the matching kernel sources.

## Contributing

> [!TIP]
> This part is a TL;DR version of the porting process. For the full version,
> please visit
> https://github.com/freebsd/drm-kmod/wiki/Porting-a-new-version-of-DRM-drivers-from-Linux.

1. Clone Linux:

    ```sh
    git clone git://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git /path/to/linux-src
    ```

2. Extract Linux patches:

    ```sh
    ./scripts/drmgeneratepatch \
        /path/to/linux-src \
        /path/to/patches-6.7 \
        v6.6..v6.7
    ```

3. Filter out already applied patches:

    ```sh
    ./scripts/drmcheckapplied /path/to/patches-6.7
    ```

4. Apply patches to `drm-kmod`:

    ```sh
    ./scripts/drmpatch /path/to/patches-6.7
    ```

## Releasing & Publishing FreeBSD Ports

- **Port origin(s) in `VaultBSD/ports`:** `graphics/virtio-gpu-drm-kmod` (`releng-15.1`), `x11/spice-hypr-resize` (`all`)
- **Published target coverage (`poudriere/pkglist`):** `releng-15.1` (`graphics/virtio-gpu-drm-kmod`) and `all` (`x11/spice-hypr-resize`)

This repository contains only source code and release tags (`vX.Y.Z`). Port definitions (`Makefile`, `distinfo`, `pkg-plist`) live in [`VaultBSD/ports`](https://github.com/VaultBSD/ports), and [`VaultBSD/ports-publisher`](https://github.com/VaultBSD/ports-publisher) builds the overlay packages with `poudriere` on the FreeBSD builder (`[self-hosted, freebsd, poudriere]`), signs the `pkg` catalogue with **ML-DSA-87**, and publishes atomically to Cloudflare R2 (`https://ports.vaultbsd.org/`).

### One-Time Builder Prerequisites

1. `VaultBSD/ports-publisher` (`main` branch) must have secrets `PKG_SIGNING_KEY`, `R2_ACCESS_KEY_ID`, `R2_SECRET_ACCESS_KEY`, `PORTS_REPO_TOKEN` (`Contents: Read-only` on `VaultBSD/ports`) and repository variables `CLOUDFLARE_ACCOUNT_ID` and `R2_BUCKET`.
2. Bootstrap the `poudriere` jails and base ports trees once on the FreeBSD builder (idempotent; first run builds world from `src.git` per target):

   ```sh
   gh workflow run setup-builder.yml -R VaultBSD/ports-publisher --ref main -f ports_ref=main
   ```

### End-to-End Release Flow (Source Update -> Published Package)

1. **Merge source changes and push a release tag in this repository**

   ```sh
   git tag v0.1.2
   git push origin v0.1.2
   ```

2. **Bump the port(s) and regenerate `distinfo` in `VaultBSD/ports`**

   Both `graphics/virtio-gpu-drm-kmod` and `x11/spice-hypr-resize` pin explicit `GH_TAGNAME` values, so edit `DISTVERSION` and `GH_TAGNAME` in the port `Makefile`(s) inside a `VaultBSD/ports` checkout, then regenerate checksums on FreeBSD and open a PR:

   ```sh
   sh scripts/bump-port.sh --resum graphics/virtio-gpu-drm-kmod
   sh scripts/bump-port.sh --resum x11/spice-hypr-resize
   sh scripts/check-tree.sh
   ```

3. **Review and merge the PR in `VaultBSD/ports`**

   Confirm `Check ports tree` (`check.yml`) passes on the PR, review the `Makefile`/`distinfo`/`pkg-plist` diff, and merge into `main`.

4. **Build, sign, and publish with `VaultBSD/ports-publisher` (`publish.yml`)**

   Always run `publish.yml` against `VaultBSD/ports-publisher` `main` (all builds run on `[self-hosted, freebsd, poudriere]`):

   - **Dry run (build and ML-DSA-87 sign without uploading to R2):**

     ```sh
     gh workflow run publish.yml -R VaultBSD/ports-publisher --ref main \
       -f target=releng-15.1 \
       -f ports_ref=main \
       -f publish=false
     ```

   - **Real publish to `https://ports.vaultbsd.org/` (all enabled targets, or replace `all` with `releng-15.1`):**

     ```sh
     gh workflow run publish.yml -R VaultBSD/ports-publisher --ref main \
       -f target=all \
       -f ports_ref=main \
       -f publish=true \
       -f refresh_jails=false \
       -f allow_partial=false
     ```

   - **Monitor the workflow run from the CLI:**

     ```sh
     gh run list -R VaultBSD/ports-publisher -w publish.yml -L 5
     gh run watch -R VaultBSD/ports-publisher
     ```

   **`publish.yml` inputs:**

   | Input | Default | Purpose |
   | --- | --- | --- |
   | `target` | `all` | Target to build (`all`, `releng-15.1`, `releng-15.2`, `stable-15`, `current-16`) |
   | `ports_ref` | `main` | Branch, tag, or commit SHA in `VaultBSD/ports` to check out |
   | `publish` | `true` | Upload to R2 (`false` performs a build-and-sign dry run only) |
   | `refresh_jails` | `false` | Update base ports trees and rebuild poudriere jails from `src.git` before building (slow) |
   | `allow_partial` | `false` | Continue publishing even if some listed origins fail or are missing (prunes them from R2) |

   Per target, `scripts/build-target.sh` mounts `VaultBSD/ports` as `-O vaultbsd-overlay`, runs `poudriere bulk`, keeps only VaultBSD `.pkg` files, and signs with `pkg repo ... mldsa:<PKG_SIGNING_KEY>`. When `publish=true`, `scripts/publish-r2.sh` validates the `$PKGSIGN:mldsa$` signature headers, syncs `All/*.pkg` first, uploads the signed catalogue with `meta.conf` last, and prunes stale `.pkg` files.

5. **Verify on a FreeBSD host**

   ```sh
   pkg update && pkg upgrade
   ```

### Adding & Publishing a New Port

1. Tag the new source repository release (e.g. `v0.1.0`).
2. Add `<category>/<port>/` (`Makefile` using `USE_GITHUB=yes`, `GH_ACCOUNT=VaultBSD`, `GH_TAGNAME=v${DISTVERSION}`, `pkg-descr`, `pkg-plist`, and `distinfo` generated on FreeBSD with `sh scripts/bump-port.sh --resum <category>/<port>`).
3. Register `<category>/<port>` (optionally `@flavor` and `!target,...` exclusions) in `poudriere/pkglist` inside `VaultBSD/ports`.
4. Run `sh scripts/check-tree.sh` and push your branch as a PR in `VaultBSD/ports`.
5. Run a **dry-run build** pointing at your PR branch (`ports_ref=<pr-branch>`) before merging:

   ```sh
   gh workflow run publish.yml -R VaultBSD/ports-publisher --ref main \
     -f target=releng-15.1 \
     -f ports_ref=<pr-branch> \
     -f publish=false
   ```

6. Once the dry run passes, merge the PR into `VaultBSD/ports` `main` and publish to R2:

   ```sh
   gh workflow run publish.yml -R VaultBSD/ports-publisher --ref main \
     -f target=all \
     -f ports_ref=main \
     -f publish=true
   ```
