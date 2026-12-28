"""Loads the quirk into the real ZHA library, feeds it the frames the firmware produced in
test/sim.c, and checks the entities. Needs: pip install zha zha-quirks
Usage: python test_quirk.py frames.txt"""
import asyncio, pathlib, sys
from unittest.mock import AsyncMock, MagicMock

import zhaquirks, zigpy.application, zigpy.config, zigpy.types as t, zigpy.zdo.types as zdo_t
from zigpy.profiles import zha as zha_profile
from zigpy.zcl import foundation
from zha.application.gateway import Gateway
from zha.application.helpers import CoordinatorConfiguration, ZHAConfiguration, ZHAData

HERE = pathlib.Path(__file__).resolve().parent


class App(zigpy.application.ControllerApplication):
    async def send_packet(self, packet): ...
    async def connect(self): ...
    async def disconnect(self): ...
    async def start_network(self): ...
    async def force_remove(self, dev): ...
    async def add_endpoint(self, descriptor): ...
    async def permit_ncp(self, time_s=60): ...
    async def permit_with_link_key(self, node, link_key, time_s=60): ...
    async def reset_network_info(self): ...
    async def write_network_info(self, *, network_info, node_info): ...
    async def load_network_info(self, *, load_devices=False): ...


async def main():
    zhaquirks.setup(str(HERE.parent / "home-assistant"))
    app = App({zigpy.config.CONF_DATABASE: None, zigpy.config.CONF_DEVICE: {zigpy.config.CONF_DEVICE_PATH: "/dev/null"}})
    gateway = Gateway(ZHAData(config=ZHAConfiguration(coordinator_configuration=CoordinatorConfiguration(path="/dev/null"))))
    gateway.application_controller = app
    ieee = t.EUI64.convert("11:22:33:44:55:66:77:88")
    raw = app.add_device(nwk=0x1234, ieee=ieee)
    raw.node_desc = zdo_t.NodeDescriptor(
        logical_type=zdo_t.LogicalType.Router, complex_descriptor_available=0, user_descriptor_available=0, reserved=0,
        aps_flags=0, frequency_band=zdo_t.NodeDescriptor.FrequencyBand.Freq2400MHz,
        mac_capability_flags=zdo_t.NodeDescriptor.MACCapabilityFlags.AllocateAddress | zdo_t.NodeDescriptor.MACCapabilityFlags.MainsPowered,
        manufacturer_code=0x131B, maximum_buffer_size=82, maximum_incoming_transfer_size=82, server_mask=0,
        maximum_outgoing_transfer_size=82, descriptor_capability_field=0)
    ep = raw.add_endpoint(1)
    ep.profile_id, ep.device_type = zha_profile.PROFILE_ID, zha_profile.DeviceType.RANGE_EXTENDER
    for c in (0x0000, 0x0003, 0xFC10):
        ep.add_input_cluster(c)
    ep.status = 1
    raw.manufacturer, raw.model = "Mailbox", "House receiver"
    raw.status = 2
    for name, reply in (("request", None),):
        setattr(raw, name, AsyncMock(side_effect=asyncio.TimeoutError))
    from zha.quirks import DEVICE_REGISTRY as REG
    device = REG.resolve(raw) if hasattr(REG, "resolve") else REG.get_device(raw)
    print("quirk applied:", type(device).__name__, device.endpoints[1].in_clusters[0xFC10].name)
    app.devices[ieee] = device
    cluster = device.endpoints[1].in_clusters[0xFC10]
    writes = []

    async def write(attributes, *a, **k):
        writes.append(dict(attributes))
        return [[foundation.WriteAttributesStatusRecord(foundation.Status.SUCCESS)]]

    zha_device = gateway.get_or_create_device(device)
    await zha_device.async_initialize(from_cache=True)
    ents = {str(e.fallback_name or e.translation_key or type(e).__name__): e for e in zha_device.platform_entities.values()}
    print(len(ents), "entities")

    n = 0
    for line in pathlib.Path(sys.argv[1]).read_text().split():
        data = bytes.fromhex(line)
        device.packet_received(t.ZigbeePacket(
            src=t.AddrModeAddress(addr_mode=t.AddrMode.NWK, address=0x1234), src_ep=1,
            dst=t.AddrModeAddress(addr_mode=t.AddrMode.NWK, address=0), dst_ep=1,
            tsn=data[1], profile_id=260, cluster_id=0xFC10, data=t.SerializableBytes(data)))
        n += 1
    await asyncio.sleep(0.1)
    print(n, "frames fed in; cluster cache:", cluster.get("battery"), cluster.get("last_event"))
    for name, e in sorted(ents.items()):
        s = e.state
        v = next((getattr(s, k) for k in ("native_value", "current_option", "is_on", "state") if hasattr(s, k)), "-")
        print(f"  {type(e).PLATFORM.value:14} {name:26} {v}")
    cluster.write_attributes = write
    await ents["Mail cooldown"].async_set_native_value(30)
    await ents["Buzzer delay"].async_set_native_value(1.5)
    await ents["Buzzer pattern"].async_select_option("Trill")
    await ents["Auto power"].async_turn_off()
    await ents["Run sweep at next wake"].async_press()
    print("writes:", writes)


asyncio.run(main())
