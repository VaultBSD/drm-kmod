PORTNAME=	virtio-gpu-drm-kmod
DISTVERSION=	6.12.110
CATEGORIES=	graphics kld

MAINTAINER=	skynet.vasyl@gmail.com
COMMENT=	VirtIO GPU Direct Rendering Manager (DRM) kernel modules
WWW=		https://github.com/skynet-core/drm-kmod

LICENSE=	BSD2CLAUSE MIT GPLv2
LICENSE_COMB=	multi

ONLY_FOR_ARCHS=	amd64 aarch64
ONLY_FOR_ARCHS_REASON=	virtio_gpu_drm is supported on amd64 and aarch64

CONFLICTS_INSTALL=	drm-latest-kmod \
			drm-515-kmod \
			drm-61-kmod \
			drm-66-kmod \
			drm-612-kmod

USES=		kmod uidfix
USE_GITHUB=	yes
GH_ACCOUNT=	skynet-core
GH_PROJECT=	drm-kmod
GH_TAGNAME?=	releng/15.2

MAKE_ENV+=	MAKEOBJDIRPREFIX=${WRKSRC}/obj
MAKE_ARGS+=	KMODS="dmabuf drm virtio" \
		NO_XREF=yes

SUB_FILES=	pkg-message
SUB_LIST=	PORTNAME=${PORTNAME} \
		OPSYS=${OPSYS} \
		OSREL=${OSREL}

PLIST_FILES=	${KMODDIR}/dmabuf.ko \
		${KMODDIR}/drm.ko \
		${KMODDIR}/virtio_gpu_drm.ko

.include <bsd.port.options.mk>

.if ${OPSYS} != FreeBSD
IGNORE=		not supported on anything but FreeBSD (missing linuxkpi functionality)
.elif ${OSVERSION} < 1500509
IGNORE=		not supported on FreeBSD < 1500509, no kernel support
.elif 1600000 <= ${OSVERSION} && ${OSVERSION} < 1600018
IGNORE=		not supported on FreeBSD 16 before 1600018, no kernel support
.endif

pre-build:
	${MKDIR} ${WRKSRC}/obj
	(cd ${WRKSRC}; ${SETENV} ${MAKE_ENV} ${MAKE_CMD} ${MAKE_ARGS} obj)

.include <bsd.port.mk>
