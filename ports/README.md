# FreeBSD Ports

This directory contains FreeBSD ports for the `virtio-gpu` DRM kernel modules
and the separate userland helper tools in this repository.

## Layout

- `graphics/virtio-gpu-drm-kmod`: Pure `USES=kmod` port building
  `dmabuf.ko`, `drm.ko`, and `virtio_gpu_drm.ko` (`KMODS="dmabuf drm virtio"`)
  with zero userland dependencies. Conflicts with stock `drm-*-kmod` packages
  because `virtio_gpu_drm.ko` requires matched `drm.ko` / `dmabuf.ko` helpers.
- `x11/spice-hypr-resize`: Standalone userland port building
  `libexec/spice-hypr-resize` from `scripts/qemu/spice-hypr-resize.c` with no
  kernel source dependencies.

Keeping kernel modules and userland helpers in separate ports allows
`virtio-gpu-drm-kmod` to build in minimal kmod jails without pulling in X11 or
userland libraries.

## Quick Start for Beginners (FreeBSD stable/15 Guest)

Follow these steps inside your FreeBSD stable/15 guest as `root` (`su -`) to
download, build, package, install, and verify the ports.

### 1. Install Prerequisites

1. Make sure your installed and running kernels match, then install `git` and
   FreeBSD kernel sources matching your kernel:

   ```sh
   freebsd-version -k
   freebsd-version -r
   pkg install -y git
   pkg install -y -r FreeBSD-base FreeBSD-src FreeBSD-src-sys
   test -r /usr/src/sys/conf/kmod.mk
   ```

   If `freebsd-version -k` is newer than `freebsd-version -r`, reboot first
   (`shutdown -r now`) before building kernel modules. If your `stable/15` system
   tracks `/usr/src` via Git rather than pkgbase, clone
   `https://git.freebsd.org/src.git` (`-b stable/15`) at the commit matching
   `uname -v` into `/usr/src`.

2. Get the FreeBSD ports framework. If you already have `/usr/ports` on your
   system, skip this step. Otherwise, you can either clone the full ports tree
   into `/usr/ports` or do a small sparse checkout of only `Mk`, `Templates`,
   and `Keywords` into `/tmp/ports-framework`:

   ```sh
   git clone --depth 1 --filter=blob:none --sparse \
       https://github.com/freebsd/freebsd-ports.git /tmp/ports-framework
   git -C /tmp/ports-framework sparse-checkout set Mk Templates Keywords
   ```

3. *(Optional)* Only if you also want to build `x11/spice-hypr-resize` (for
   dynamic display resizing with Hyprland + SPICE/virt-manager), install its
   userland build and runtime dependencies:

   ```sh
   pkg install -y libdrm spice-protocol
   ```

   *(Note: A full `/usr/ports` tree resolves `BUILD_DEPENDS` and `LIB_DEPENDS`
   automatically—or via `make install-missing-packages`—whereas the sparse
   `/tmp/ports-framework` checkout omits those port directories and also avoids
   building `libdrm`'s toolchain from source.)*

### 2. Download This Repository

Clone the `stable/15` branch of this repository:

```sh
git clone --branch stable/15 https://github.com/VaultBSD/drm-kmod.git ~/drm-kmod
cd ~/drm-kmod
```

### 3. Build and Install the Ports

If a stock `drm-*-kmod` package (such as `drm-612-kmod`) is currently
installed, remove it first so `/boot/modules/drm.ko` and `dmabuf.ko` do not
conflict:

```sh
pkg delete -y drm-612-kmod || true
```

#### Option A: Build `.pkg` files locally and install with `pkg` *(Recommended)*

This builds clean packages directly from your local checkout, checks their
file lists, and exports `.pkg` files into `/tmp/virtio-pkgs`:

```sh
# Kernel modules only (omit --portsdir if using /usr/ports):
sh scripts/test-ports.sh --only kmod \
    --portsdir /tmp/ports-framework \
    --out-dir /tmp/virtio-pkgs

# Or build BOTH virtio-gpu-drm-kmod and spice-hypr-resize:
sh scripts/test-ports.sh --all \
    --portsdir /tmp/ports-framework \
    --out-dir /tmp/virtio-pkgs
```

Install the built package(s):

```sh
pkg add -f /tmp/virtio-pkgs/virtio-gpu-drm-kmod-*.pkg
# Optional, if you built spice-hypr-resize too:
pkg add -f /tmp/virtio-pkgs/spice-hypr-resize-*.pkg
```

#### Option B: Build and install directly with `make`

If you have a full `/usr/ports` tree (or pass `PORTSDIR=/tmp/ports-framework`)
and want ports `make` to fetch from GitHub instead of using your local git
checkout, pass `NO_CHECKSUM=yes` until a tagged release generates `distinfo`:

```sh
make -C ports/graphics/virtio-gpu-drm-kmod \
    PORTSDIR=/tmp/ports-framework NO_CHECKSUM=yes install clean

# Optional userland resize helper:
make -C ports/x11/spice-hypr-resize \
    PORTSDIR=/tmp/ports-framework NO_CHECKSUM=yes install clean
```

### 4. Configure FreeBSD and Reboot

1. Disable the base `vtgpu(4)` framebuffer driver in `/boot/loader.conf` so
   `virtio_gpu_drm` can attach to the GPU:

   ```sh
   grep -q 'hint.vtgpu.0.disabled' /boot/loader.conf || \
       printf '%s\n' 'hint.vtgpu.0.disabled="1"' >> /boot/loader.conf
   ```

2. Load `virtio_gpu_drm` automatically at boot and add your desktop user (for
   example `freebsd`) to the `video` group:

   ```sh
   sysrc kld_list+=virtio_gpu_drm
   pw groupmod video -m freebsd
   ```

3. *(Optional, for `spice-hypr-resize`)* Grant your desktop user access to the
   SPICE agent channel and launch the helper from `~/.config/hypr/hyprland.lua`:

   ```sh
   printf '%s\n' 'own vtcon/com.redhat.spice.0 freebsd' >> /etc/devfs.conf
   ```

   ```lua
   hl.on("hyprland.start", function()
       hl.exec_cmd("/usr/local/libexec/spice-hypr-resize 2")
   end)
   ```

4. Reboot to activate the new kernel modules:

   ```sh
   shutdown -r now
   ```

### 5. Verify and Manage

After rebooting, verify the package, loaded modules, and DRM device nodes:

```sh
pkg info virtio-gpu-drm-kmod
kldstat | grep -E 'virtio_gpu_drm|drm\.ko|dmabuf'
ls -l /dev/dri
```

You should see `virtio_gpu_drm.ko`, `drm.ko`, and `dmabuf.ko` in `kldstat`,
along with `/dev/dri/card0` and `/dev/dri/renderD128`. If `virtio_gpu_drm.ko`
is loaded but `/dev/dri/card0` is missing, re-enable the disabled newbus node:

```sh
devctl enable vtgpu0
```

- **After kernel upgrades:** Kernel modules must match the running kernel ABI.
  Upgrade `/usr/src` (`pkg upgrade -r FreeBSD-base FreeBSD-src FreeBSD-src-sys`),
  reboot into the new kernel, and rebuild/reinstall `virtio-gpu-drm-kmod`.
- **To uninstall:** Run `pkg delete virtio-gpu-drm-kmod` (and `spice-hypr-resize`
  if installed), remove `virtio_gpu_drm` from `kld_list` and
  `hint.vtgpu.0.disabled="1"` from `/boot/loader.conf`, and reboot.

---

## Maintainer Reference

### Testing Locally from the Working Tree

On FreeBSD (with `/usr/ports` and `/usr/src` present, or passing `--portsdir`
and `--src-base`), package and validate both ports from the current checkout:

```sh
sh scripts/test-ports.sh --all
```

To test only the kernel module port or only the userland port:

```sh
sh scripts/test-ports.sh --only kmod
sh scripts/test-ports.sh --only userland
```

### Cutting a Release

Before submitting or publishing a release, pin `GH_TAGNAME` in both port
`Makefile`s to an immutable tag or commit SHA and generate `distinfo`:

```sh
make -C ports/graphics/virtio-gpu-drm-kmod makesum
make -C ports/x11/spice-hypr-resize makesum
```

### Using as a Poudriere Overlay

Add this directory as a Poudriere overlay to build packages into your own
repository:

```sh
poudriere bulk -j 15stable-amd64 -O /path/to/drm-kmod/ports \
    graphics/virtio-gpu-drm-kmod x11/spice-hypr-resize
```
