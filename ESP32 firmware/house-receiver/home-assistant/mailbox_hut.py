"""ZHA quirk for the Mailbox hut house receiver.

Goes in the folder that custom_quirks_path points to. See the README next to the firmware.
The attribute IDs match the table in main/house.c.
"""

from typing import Final

import zigpy.types as t
from zigpy.zcl.foundation import BaseAttributeDefs, ZCLAttributeDef, ZCLHeader

try:  # Home Assistant from about mid 2026
    from zhaquirks.builder import (
        BinarySensorDeviceClass,
        EntityType,
        QuirkBuilder,
        SensorDeviceClass,
        SensorStateClass,
    )
    from zhaquirks.clusters import CustomCluster
except ImportError:  # older versions
    from zigpy.quirks import CustomCluster
    from zigpy.quirks.v2 import (
        BinarySensorDeviceClass,
        EntityType,
        QuirkBuilder,
        SensorDeviceClass,
        SensorStateClass,
    )


class BuzzerPattern(t.enum8):
    """Beep patterns built into the hut."""

    One_short = 0
    Two_short = 1
    Three_short = 2
    One_long = 3
    Two_long = 4
    Trill = 5
    Short_long = 6
    Two_seconds = 7


class HutCluster(CustomCluster):
    """Everything the house receiver knows about the hut."""

    cluster_id = 0xFC10
    name = "Mailbox hut"
    ep_attribute = "mailbox_hut"
    # The receiver uses plain frames. Without this, ZHA adds a manufacturer code to every write.
    manufacturer_id_override = ZCLHeader.NO_MANUFACTURER_ID

    class AttributeDefs(BaseAttributeDefs):
        """Attributes."""

        mail_door: Final = ZCLAttributeDef(id=0x0000, type=t.Bool, access="rp")
        package_door: Final = ZCLAttributeDef(id=0x0001, type=t.Bool, access="rp")
        has_mail: Final = ZCLAttributeDef(id=0x0002, type=t.Bool, access="rp")
        has_packages: Final = ZCLAttributeDef(id=0x0003, type=t.Bool, access="rp")
        hut_online: Final = ZCLAttributeDef(id=0x0004, type=t.Bool, access="rp")
        last_event: Final = ZCLAttributeDef(id=0x0005, type=t.CharacterString, access="rp")
        battery: Final = ZCLAttributeDef(id=0x0006, type=t.uint16_t, access="rp")
        uplink_rssi: Final = ZCLAttributeDef(id=0x0008, type=t.int16s, access="rp")
        uplink_snr: Final = ZCLAttributeDef(id=0x0009, type=t.int8s, access="rp")
        downlink_rssi: Final = ZCLAttributeDef(id=0x000A, type=t.int16s, access="rp")
        downlink_snr: Final = ZCLAttributeDef(id=0x000B, type=t.int8s, access="rp")
        last_link: Final = ZCLAttributeDef(id=0x000C, type=t.CharacterString, access="rp")
        received: Final = ZCLAttributeDef(id=0x000D, type=t.uint32_t, access="rp")
        duplicates: Final = ZCLAttributeDef(id=0x000E, type=t.uint32_t, access="rp")
        missed: Final = ZCLAttributeDef(id=0x000F, type=t.uint32_t, access="rp")
        log_line: Final = ZCLAttributeDef(id=0x0010, type=t.CharacterString, access="rp")
        settings_applied: Final = ZCLAttributeDef(id=0x0011, type=t.Bool, access="rp")
        last_sweep: Final = ZCLAttributeDef(id=0x0012, type=t.CharacterString, access="rp")
        temperature: Final = ZCLAttributeDef(id=0x0013, type=t.int16s, access="rp")  # 0.1 °C

        mail_cooldown: Final = ZCLAttributeDef(id=0x0100, type=t.uint8_t, access="rwp")
        package_cooldown: Final = ZCLAttributeDef(id=0x0101, type=t.uint8_t, access="rwp")
        abandoned_timer: Final = ZCLAttributeDef(id=0x0102, type=t.uint8_t, access="rwp")
        led_time: Final = ZCLAttributeDef(id=0x0103, type=t.uint8_t, access="rwp")
        camera_led_time: Final = ZCLAttributeDef(id=0x0104, type=t.uint8_t, access="rwp")
        checkin_interval: Final = ZCLAttributeDef(id=0x0105, type=t.uint8_t, access="rwp")
        start_power: Final = ZCLAttributeDef(id=0x0106, type=t.int8s, access="rwp")
        max_power: Final = ZCLAttributeDef(id=0x0107, type=t.int8s, access="rwp")
        retries: Final = ZCLAttributeDef(id=0x0108, type=t.uint8_t, access="rwp")
        static_sf: Final = ZCLAttributeDef(id=0x0109, type=t.uint8_t, access="rwp")
        auto_sf: Final = ZCLAttributeDef(id=0x010A, type=t.Bool, access="rwp")
        auto_power: Final = ZCLAttributeDef(id=0x010B, type=t.Bool, access="rwp")
        buzzer_mail: Final = ZCLAttributeDef(id=0x010C, type=t.Bool, access="rwp")
        buzzer_package: Final = ZCLAttributeDef(id=0x010D, type=t.Bool, access="rwp")
        buzzer_delay: Final = ZCLAttributeDef(id=0x010E, type=t.uint8_t, access="rwp")
        buzzer_pattern: Final = ZCLAttributeDef(id=0x010F, type=t.uint8_t, access="rwp")
        run_sweep: Final = ZCLAttributeDef(id=0x0110, type=t.Bool, access="rwp")


CLUSTER = HutCluster.cluster_id
quirk = QuirkBuilder("Mailbox", "House receiver").replaces(HutCluster)

for attribute, name, device_class in (
    ("mail_door", "Mail door", BinarySensorDeviceClass.DOOR),
    ("package_door", "Package door", BinarySensorDeviceClass.DOOR),
    ("has_mail", "Has mail", None),
    ("has_packages", "Has packages", None),
    ("hut_online", "Mailbox online", BinarySensorDeviceClass.CONNECTIVITY),
):
    quirk.binary_sensor(
        attribute, CLUSTER, entity_type=EntityType.STANDARD, device_class=device_class,
        translation_key=attribute, fallback_name=name,
    )

quirk.sensor("last_event", CLUSTER, translation_key="last_event", fallback_name="Last event")
quirk.sensor(
    "battery", CLUSTER, divisor=1000, suggested_display_precision=2, unit="V",
    device_class=SensorDeviceClass.VOLTAGE, state_class=SensorStateClass.MEASUREMENT,
    translation_key="hut_battery", fallback_name="Hut battery",
)
quirk.sensor(
    "temperature", CLUSTER, divisor=10, suggested_display_precision=1, unit="°C",
    device_class=SensorDeviceClass.TEMPERATURE, state_class=SensorStateClass.MEASUREMENT,
    translation_key="mailbox_temperature", fallback_name="Mailbox temperature",
)
quirk.sensor(
    "settings_applied", CLUSTER, entity_type=EntityType.DIAGNOSTIC,
    attribute_converter=lambda applied: "Applied" if applied else "Pending",
    translation_key="config_status", fallback_name="Config status",
)

for attribute, name, unit, divisor, device_class in (
    ("uplink_rssi", "Uplink RSSI", "dBm", 1, SensorDeviceClass.SIGNAL_STRENGTH),
    ("uplink_snr", "Uplink SNR", "dB", 1, None),
    ("downlink_rssi", "Downlink RSSI", "dBm", 1, SensorDeviceClass.SIGNAL_STRENGTH),
    ("downlink_snr", "Downlink SNR", "dB", 4, None),
):
    quirk.sensor(
        attribute, CLUSTER, divisor=divisor, unit=unit, device_class=device_class,
        suggested_display_precision=0 if divisor == 1 else 1,
        state_class=SensorStateClass.MEASUREMENT, entity_type=EntityType.DIAGNOSTIC,
        translation_key=attribute, fallback_name=name,
    )

for attribute, name in (
    ("received", "Messages received"),
    ("duplicates", "Duplicate messages"),
    ("missed", "Missed messages"),
):
    quirk.sensor(
        attribute, CLUSTER, suggested_display_precision=0,
        state_class=SensorStateClass.TOTAL_INCREASING, entity_type=EntityType.DIAGNOSTIC,
        translation_key=attribute, fallback_name=name,
    )

for attribute, name in (
    ("last_link", "Last message link"),
    ("log_line", "Log line"),
    ("last_sweep", "Last sweep summary"),
):
    quirk.sensor(
        attribute, CLUSTER, entity_type=EntityType.DIAGNOSTIC,
        translation_key=attribute, fallback_name=name,
    )

for attribute, name, low, high, unit in (
    ("mail_cooldown", "Mail cooldown", 0, 240, "min"),
    ("package_cooldown", "Package cooldown", 0, 240, "min"),
    ("abandoned_timer", "Abandoned timer", 0, 240, "min"),
    ("led_time", "LED time", 0, 240, "s"),
    ("camera_led_time", "Camera LED max time", 0, 240, "min"),
    ("checkin_interval", "Check-in interval", 0, 240, "h"),
    ("start_power", "Starting power", -9, 22, "dBm"),
    ("max_power", "Maximum power", -9, 22, "dBm"),
    ("retries", "Retries", 0, 15, None),
    ("static_sf", "Spreading factor", 7, 12, None),
):
    quirk.number(
        attribute, CLUSTER, min_value=low, max_value=high, step=1, unit=unit, mode="box",
        translation_key=attribute, fallback_name=name,
    )
quirk.number(
    "buzzer_delay", CLUSTER, min_value=0, max_value=3.5, step=0.5, multiplier=0.5, unit="s",
    mode="box", translation_key="buzzer_delay", fallback_name="Buzzer delay",
)
quirk.enum(
    "buzzer_pattern", BuzzerPattern, CLUSTER,
    translation_key="buzzer_pattern", fallback_name="Buzzer pattern",
)

for attribute, name in (
    ("auto_sf", "Auto spreading factor"),
    ("auto_power", "Auto power"),
    ("buzzer_mail", "Buzzer on mail door"),
    ("buzzer_package", "Buzzer on package door"),
):
    quirk.switch(attribute, CLUSTER, translation_key=attribute, fallback_name=name)

quirk.write_attr_button(
    "run_sweep", 1, CLUSTER, translation_key="run_sweep", fallback_name="Run sweep at next wake",
)

quirk.add_to_registry()
