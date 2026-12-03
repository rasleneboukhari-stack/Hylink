################################################################################
#
# hylink: built from this repository. After a source change: make hylink-rebuild
#
################################################################################

HYLINK_VERSION = local
HYLINK_SITE = $(BR2_EXTERNAL_HYLINK_PATH)/..
HYLINK_SITE_METHOD = local
HYLINK_OVERRIDE_SRCDIR_RSYNC_EXCLUSIONS = --exclude "/build*" --exclude /cmake-build-*
HYLINK_LICENSE = MIT
HYLINK_LICENSE_FILES = LICENSE
HYLINK_DEPENDENCIES = host-pkgconf libnl
HYLINK_CONF_OPTS = -DHYLINK_BUILD_TESTS=OFF

define HYLINK_INSTALL_CONFIG
	$(INSTALL) -D -m 0644 $(@D)/src/hylinkd/hylinkd.conf.example \
		$(TARGET_DIR)/etc/hylink/hylinkd.conf.example
endef
HYLINK_POST_INSTALL_TARGET_HOOKS += HYLINK_INSTALL_CONFIG

define HYLINK_INSTALL_INIT_SYSTEMD
	$(INSTALL) -D -m 0644 $(@D)/systemd/hylinkd@.service \
		$(TARGET_DIR)/usr/lib/systemd/system/hylinkd@.service
endef

$(eval $(cmake-package))
