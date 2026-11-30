#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Host-side validation for FreeBSD ports layout, separation, and test assets."""

from pathlib import Path
import re
import subprocess
import unittest


REPO = Path(__file__).resolve().parent.parent


def read_text(relpath: str) -> str:
    return (REPO / relpath).read_text(encoding="utf-8")


def check_ucl_message(text: str, required_tokens: tuple[str, ...]) -> None:
    if text.count("[") != text.count("]") or "[" not in text:
        raise AssertionError("Unbalanced or missing UCL top-level array brackets")
    if text.count("{") != text.count("}") or "{" not in text:
        raise AssertionError("Unbalanced or missing UCL object braces")
    if "<<EOM" not in text or "\nEOM\n" not in text:
        raise AssertionError("Missing <<EOM / EOM heredoc delimiters in UCL message")
    for token in required_tokens:
        if token not in text:
            raise AssertionError(f"Missing expected token {token!r} in pkg-message.in")


class PortsMetadataTest(unittest.TestCase):
    def test_required_files_exist(self) -> None:
        required = (
            "ports/README.md",
            "ports/graphics/virtio-gpu-drm-kmod/Makefile",
            "ports/graphics/virtio-gpu-drm-kmod/pkg-descr",
            "ports/graphics/virtio-gpu-drm-kmod/files/pkg-message.in",
            "ports/x11/spice-hypr-resize/Makefile",
            "ports/x11/spice-hypr-resize/pkg-descr",
            "ports/x11/spice-hypr-resize/files/pkg-message.in",
            "scripts/qemu/gamma-smoke.c",
            "scripts/test-ports.sh",
        )
        for relpath in required:
            path = REPO / relpath
            self.assertTrue(path.is_file(), f"Missing {relpath}")

    def test_kmod_port_makefile_and_separation(self) -> None:
        mk = read_text("ports/graphics/virtio-gpu-drm-kmod/Makefile")
        self.assertRegex(mk, r"(?m)^PORTNAME=\s*virtio-gpu-drm-kmod$")
        self.assertRegex(mk, r"(?m)^USES=\s*.*\bkmod\b")
        self.assertIn('KMODS="dmabuf drm virtio"', mk)
        self.assertIn("NO_XREF=yes", mk)
        self.assertIn("drm-612-kmod", mk)
        for ko in ("dmabuf.ko", "drm.ko", "virtio_gpu_drm.ko"):
            self.assertIn(f"${{KMODDIR}}/{ko}", mk)
        for forbidden in ("BUILD_DEPENDS", "LIB_DEPENDS", "RUN_DEPENDS", "spice-hypr-resize"):
            self.assertNotIn(forbidden, mk)

    def test_userland_port_makefile_and_separation(self) -> None:
        mk = read_text("ports/x11/spice-hypr-resize/Makefile")
        self.assertRegex(mk, r"(?m)^PORTNAME=\s*spice-hypr-resize$")
        self.assertNotRegex(mk, r"(?m)^USES=.*\bkmod\b")
        self.assertIn("devel/spice-protocol", mk)
        self.assertIn("graphics/libdrm", mk)
        self.assertIn("libexec/spice-hypr-resize", mk)
        self.assertIn("scripts/qemu/spice-hypr-resize.c", mk)

    def test_pkg_messages_ucl_and_contents(self) -> None:
        check_ucl_message(
            read_text("ports/graphics/virtio-gpu-drm-kmod/files/pkg-message.in"),
            ("hint.vtgpu.0.disabled=\"1\"", "virtio_gpu_drm", "devctl enable vtgpu0"),
        )
        check_ucl_message(
            read_text("ports/x11/spice-hypr-resize/files/pkg-message.in"),
            ("com.redhat.spice.0", "%%PREFIX%%/libexec/spice-hypr-resize"),
        )

    def test_gamma_lut_driver_and_smoke_test(self) -> None:
        display = read_text("drivers/gpu/drm/virtio/virtgpu_display.c")
        for sym in (
            "VIRTIO_GPU_GAMMA_LUT_SIZE",
            "drm_mode_crtc_set_gamma_size",
            "drm_crtc_enable_color_mgmt",
        ):
            self.assertIn(sym, display)

        smoke = read_text("scripts/qemu/gamma-smoke.c")
        for sym in ("GAMMA_LUT", "GAMMA_LUT_SIZE", "drmModeCrtcSetGamma", "drmModeAtomicCommit"):
            self.assertIn(sym, smoke)

    def test_ports_script_executable_and_valid_sh(self) -> None:
        script = REPO / "scripts/test-ports.sh"
        self.assertTrue(script.stat().st_mode & 0o111, "scripts/test-ports.sh must be executable")
        res = subprocess.run(["sh", "-n", str(script)], capture_output=True, text=True)
        self.assertEqual(res.returncode, 0, res.stderr)

    def test_ports_script_accepts_all_flag(self) -> None:
        script = REPO / "scripts/test-ports.sh"
        res = subprocess.run(
            ["sh", str(script), "--all", "--portsdir", "/nonexistent"],
            capture_output=True,
            text=True,
        )
        self.assertEqual(res.returncode, 1, res.stderr)
        self.assertIn("Missing ports framework", res.stderr)


if __name__ == "__main__":
    unittest.main()
