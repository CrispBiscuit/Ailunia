"""Run the control-center capture against a private, connected test desktop."""

from contextlib import ExitStack
import subprocess
import sys

import dbus
from dbusmock import MOCK_IFACE
from dbusmock.testcase import BusType, PrivateDBus, SpawnedMock


def main(command):
    nm = "org.freedesktop.NetworkManager"
    with PrivateDBus(BusType.SYSTEM), ExitStack() as stack:
        def start(template, interface=MOCK_IFACE, **properties):
            server = stack.enter_context(SpawnedMock.spawn_with_template(
                template, properties, stdout=subprocess.DEVNULL, stderr=sys.stderr
            ))
            return dbus.Interface(server.obj, interface)

        network = start("networkmanager")
        device = network.AddWiFiDevice("wlan0", "wlan0", 100)
        ssid = "esion_Wi-Fi5"
        ap = network.AddAccessPoint(device, "ap0", ssid, "02:00:00:00:00:01", 2, 5180, 54000, 95, 0)
        connection = network.AddWiFiConnection(device, "wifi", ssid, "")
        active = network.AddActiveConnection([device], connection, ap, "active0", 2)
        bus = BusType.SYSTEM.get_connection()
        manager = dbus.Interface(bus.get_object(nm, "/org/freedesktop/NetworkManager"), MOCK_IFACE)
        manager.AddProperty(nm, "PrimaryConnection", dbus.ObjectPath(active))
        wireless = dbus.Interface(bus.get_object(nm, device), MOCK_IFACE)
        wireless.AddProperty(nm + ".Device.Wireless", "ActiveAccessPoint", dbus.ObjectPath(ap))
        start("bluez5", "org.bluez.Mock").AddAdapter("hci0", "golden")
        start("upower_power_profiles_daemon", ActiveProfile="performance")
        return subprocess.run(command).returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
