PORTNAME=	spice-hypr-resize
DISTVERSION=	0.1.0
CATEGORIES=	x11

MAINTAINER=	skynet.vasyl@gmail.com
COMMENT=	Follow SPICE display resize events in Hyprland on FreeBSD
WWW=		https://github.com/skynet-core/drm-kmod

LICENSE=	BSD2CLAUSE

BUILD_DEPENDS=	spice-protocol>=0:devel/spice-protocol
LIB_DEPENDS=	libdrm.so:graphics/libdrm

USES=		localbase:ldflags
USE_GITHUB=	yes
GH_ACCOUNT=	skynet-core
GH_PROJECT=	drm-kmod
GH_TAGNAME?=	releng/15.2

SUB_FILES=	pkg-message

PLIST_FILES=	libexec/spice-hypr-resize

do-build:
	${CC} ${CFLAGS} -Wall -Wextra -Werror \
		-I${LOCALBASE}/include/libdrm \
		-I${LOCALBASE}/include/spice-1 \
		${WRKSRC}/scripts/qemu/spice-hypr-resize.c \
		${LDFLAGS} -ldrm -lm \
		-o ${WRKSRC}/spice-hypr-resize

do-install:
	${INSTALL_PROGRAM} ${WRKSRC}/spice-hypr-resize \
		${STAGEDIR}${PREFIX}/libexec/spice-hypr-resize

.include <bsd.port.mk>
