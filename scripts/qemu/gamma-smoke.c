/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Verify that virtio_gpu_drm exposes CRTC gamma LUTs (legacy gamma_size and
 * atomic GAMMA_LUT / GAMMA_LUT_SIZE) and validates LUT blob sizes.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <xf86drm.h>
#include <xf86drmMode.h>

#define EXPECTED_GAMMA_SIZE 256

static int
find_prop(int fd, uint32_t obj_id, uint32_t obj_type, const char *name,
    uint32_t *prop_id, uint64_t *prop_val)
{
	drmModeObjectProperties *props;
	int found = 0;

	props = drmModeObjectGetProperties(fd, obj_id, obj_type);
	if (!props)
		return -1;

	for (uint32_t i = 0; i < props->count_props; i++) {
		drmModePropertyRes *prop = drmModeGetProperty(fd, props->props[i]);
		if (!prop)
			continue;
		if (strcmp(prop->name, name) == 0) {
			if (prop_id)
				*prop_id = prop->prop_id;
			if (prop_val)
				*prop_val = props->prop_values[i];
			found = 1;
			drmModeFreeProperty(prop);
			break;
		}
		drmModeFreeProperty(prop);
	}

	drmModeFreeObjectProperties(props);
	return found ? 0 : -1;
}

static int
commit_gamma_blob(int fd, uint32_t crtc_id, uint32_t prop_id, uint64_t blob_id)
{
	drmModeAtomicReq *req = drmModeAtomicAlloc();
	int rc;

	if (!req) {
		errno = ENOMEM;
		return -1;
	}
	if (drmModeAtomicAddProperty(req, crtc_id, prop_id, blob_id) < 0) {
		drmModeAtomicFree(req);
		return -1;
	}
	errno = 0;
	rc = drmModeAtomicCommit(fd, req, 0, NULL);
	drmModeAtomicFree(req);
	return rc;
}

int
main(int argc, char **argv)
{
	const char *device = argc > 1 ? argv[1] : "/dev/dri/card0";
	int fd = open(device, O_RDWR | O_CLOEXEC);
	uint32_t blob256 = 0, blob128 = 0;
	int status = 1;

	if (fd < 0) {
		fprintf(stderr, "FAIL: open(%s): %s\n", device, strerror(errno));
		return 1;
	}

	drmModeRes *res = drmModeGetResources(fd);
	if (!res || res->count_crtcs <= 0) {
		fprintf(stderr, "FAIL: no CRTCs exposed on %s\n", device);
		if (res)
			drmModeFreeResources(res);
		close(fd);
		return 1;
	}
	uint32_t crtc_id = res->crtcs[0];
	drmModeFreeResources(res);

	drmModeCrtc *crtc = drmModeGetCrtc(fd, crtc_id);
	if (!crtc) {
		fprintf(stderr, "FAIL: drmModeGetCrtc(%u): %s\n",
		    crtc_id, strerror(errno));
		close(fd);
		return 1;
	}
	int gamma_size = crtc->gamma_size;
	drmModeFreeCrtc(crtc);

	if (gamma_size != EXPECTED_GAMMA_SIZE) {
		fprintf(stderr, "FAIL: CRTC %u gamma_size=%d (expected %d)\n",
		    crtc_id, gamma_size, EXPECTED_GAMMA_SIZE);
		close(fd);
		return 1;
	}
	printf("CRTC %u gamma_size=%d\n", crtc_id, gamma_size);

	uint32_t gamma_lut_id = 0, gamma_lut_size_id = 0;
	uint64_t gamma_lut_val = 0, gamma_lut_size_val = 0;
	if (find_prop(fd, crtc_id, DRM_MODE_OBJECT_CRTC, "GAMMA_LUT",
	    &gamma_lut_id, &gamma_lut_val) != 0) {
		fprintf(stderr, "FAIL: GAMMA_LUT property not exposed on CRTC %u\n",
		    crtc_id);
		close(fd);
		return 1;
	}
	if (find_prop(fd, crtc_id, DRM_MODE_OBJECT_CRTC, "GAMMA_LUT_SIZE",
	    &gamma_lut_size_id, &gamma_lut_size_val) != 0 ||
	    gamma_lut_size_val != EXPECTED_GAMMA_SIZE) {
		fprintf(stderr, "FAIL: GAMMA_LUT_SIZE=%llu (expected %d)\n",
		    (unsigned long long)gamma_lut_size_val, EXPECTED_GAMMA_SIZE);
		close(fd);
		return 1;
	}
	printf("Props: GAMMA_LUT(id=%u)=%llu GAMMA_LUT_SIZE(id=%u)=%llu\n",
	    gamma_lut_id, (unsigned long long)gamma_lut_val,
	    gamma_lut_size_id, (unsigned long long)gamma_lut_size_val);

	uint16_t orig_r[EXPECTED_GAMMA_SIZE];
	uint16_t orig_g[EXPECTED_GAMMA_SIZE];
	uint16_t orig_b[EXPECTED_GAMMA_SIZE];
	if (drmModeCrtcGetGamma(fd, crtc_id, EXPECTED_GAMMA_SIZE,
	    orig_r, orig_g, orig_b) != 0) {
		fprintf(stderr, "FAIL: initial drmModeCrtcGetGamma: %s\n",
		    strerror(errno));
		close(fd);
		return 1;
	}

	uint16_t r[EXPECTED_GAMMA_SIZE];
	uint16_t g[EXPECTED_GAMMA_SIZE];
	uint16_t b[EXPECTED_GAMMA_SIZE];
	for (int i = 0; i < EXPECTED_GAMMA_SIZE; i++) {
		r[i] = (uint16_t)(i * 256);
		g[i] = (uint16_t)(i * 192);
		b[i] = (uint16_t)(i * 128);
	}
	if (drmModeCrtcSetGamma(fd, crtc_id, EXPECTED_GAMMA_SIZE, r, g, b) != 0) {
		fprintf(stderr, "FAIL: drmModeCrtcSetGamma: %s\n", strerror(errno));
		goto out;
	}

	uint16_t r_read[EXPECTED_GAMMA_SIZE];
	uint16_t g_read[EXPECTED_GAMMA_SIZE];
	uint16_t b_read[EXPECTED_GAMMA_SIZE];
	if (drmModeCrtcGetGamma(fd, crtc_id, EXPECTED_GAMMA_SIZE,
	    r_read, g_read, b_read) != 0) {
		fprintf(stderr, "FAIL: readback drmModeCrtcGetGamma: %s\n",
		    strerror(errno));
		goto out;
	}
	for (int i = 0; i < EXPECTED_GAMMA_SIZE; i++) {
		if (r_read[i] != r[i] || g_read[i] != g[i] || b_read[i] != b[i]) {
			fprintf(stderr, "FAIL: legacy gamma mismatch at index %d\n", i);
			goto out;
		}
	}
	if (find_prop(fd, crtc_id, DRM_MODE_OBJECT_CRTC, "GAMMA_LUT",
	    NULL, &gamma_lut_val) != 0 || gamma_lut_val == 0) {
		fprintf(stderr, "FAIL: GAMMA_LUT remained 0 after SetGamma\n");
		goto out;
	}
	printf("Legacy SetGamma/GetGamma verified (GAMMA_LUT=%llu)\n",
	    (unsigned long long)gamma_lut_val);

	if (drmSetClientCap(fd, DRM_CLIENT_CAP_ATOMIC, 1) != 0) {
		fprintf(stderr, "FAIL: drmSetClientCap(ATOMIC): %s\n",
		    strerror(errno));
		goto out;
	}

	struct drm_color_lut lut256[EXPECTED_GAMMA_SIZE];
	for (int i = 0; i < EXPECTED_GAMMA_SIZE; i++) {
		lut256[i].red = (uint16_t)(i * 257);
		lut256[i].green = (uint16_t)(i * 200);
		lut256[i].blue = (uint16_t)(i * 150);
		lut256[i].reserved = 0;
	}
	if (drmModeCreatePropertyBlob(fd, lut256, sizeof(lut256), &blob256) != 0 ||
	    blob256 == 0) {
		fprintf(stderr, "FAIL: create 256-entry blob: %s\n",
		    strerror(errno));
		goto out;
	}
	if (commit_gamma_blob(fd, crtc_id, gamma_lut_id, blob256) != 0) {
		fprintf(stderr, "FAIL: atomic 256-entry GAMMA_LUT commit: %s\n",
		    strerror(errno));
		goto out;
	}
	if (find_prop(fd, crtc_id, DRM_MODE_OBJECT_CRTC, "GAMMA_LUT",
	    NULL, &gamma_lut_val) != 0 || gamma_lut_val != blob256) {
		fprintf(stderr, "FAIL: GAMMA_LUT=%llu (expected %u)\n",
		    (unsigned long long)gamma_lut_val, blob256);
		goto out;
	}
	printf("Atomic 256-entry GAMMA_LUT commit verified (blob=%u)\n", blob256);

	struct drm_color_lut lut128[128];
	memset(lut128, 0, sizeof(lut128));
	if (drmModeCreatePropertyBlob(fd, lut128, sizeof(lut128), &blob128) != 0 ||
	    blob128 == 0) {
		fprintf(stderr, "FAIL: create 128-entry blob: %s\n",
		    strerror(errno));
		goto out;
	}
	int rc = commit_gamma_blob(fd, crtc_id, gamma_lut_id, blob128);
	int saved_errno = errno;
	if (rc != -EINVAL && !(rc < 0 && saved_errno == EINVAL)) {
		fprintf(stderr,
		    "FAIL: 128-entry GAMMA_LUT returned rc=%d errno=%d (expected EINVAL)\n",
		    rc, saved_errno);
		goto out;
	}
	printf("Atomic invalid 128-entry GAMMA_LUT rejected with EINVAL\n");

	if (commit_gamma_blob(fd, crtc_id, gamma_lut_id, 0) != 0) {
		fprintf(stderr, "FAIL: atomic clear GAMMA_LUT=0: %s\n",
		    strerror(errno));
		goto out;
	}
	if (find_prop(fd, crtc_id, DRM_MODE_OBJECT_CRTC, "GAMMA_LUT",
	    NULL, &gamma_lut_val) != 0 || gamma_lut_val != 0) {
		fprintf(stderr, "FAIL: GAMMA_LUT=%llu after clear (expected 0)\n",
		    (unsigned long long)gamma_lut_val);
		goto out;
	}
	printf("Atomic clear GAMMA_LUT=0 verified\n");
	printf("PASS: CRTC gamma LUT verification on %s\n", device);
	status = 0;

out:
	drmModeCrtcSetGamma(fd, crtc_id, EXPECTED_GAMMA_SIZE, orig_r, orig_g, orig_b);
	if (blob256)
		drmModeDestroyPropertyBlob(fd, blob256);
	if (blob128)
		drmModeDestroyPropertyBlob(fd, blob128);
	close(fd);
	return status;
}
