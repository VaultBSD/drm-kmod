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

## Testing Locally from the Working Tree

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

## Cutting a Release

Before submitting or publishing a release, pin `GH_TAGNAME` in both port
`Makefile`s to an immutable tag or commit SHA and generate `distinfo`:

```sh
make -C ports/graphics/virtio-gpu-drm-kmod makesum
make -C ports/x11/spice-hypr-resize makesum
```

## Using as a Poudriere Overlay

Add this directory as a Poudriere overlay to build packages into your own
repository:

```sh
poudriere bulk -j 152amd64 -O /path/to/drm-kmod/ports \
    graphics/virtio-gpu-drm-kmod x11/spice-hypr-resize
```
