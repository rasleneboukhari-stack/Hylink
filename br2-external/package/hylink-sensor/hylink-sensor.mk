################################################################################
#
# hylink-sensor: kernel module, built from this repository
#
################################################################################

HYLINK_SENSOR_VERSION = local
HYLINK_SENSOR_SITE = $(BR2_EXTERNAL_HYLINK_PATH)/../kernel/hylink-sensor
HYLINK_SENSOR_SITE_METHOD = local
HYLINK_SENSOR_LICENSE = GPL-2.0

$(eval $(kernel-module))
$(eval $(generic-package))
