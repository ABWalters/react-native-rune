"""A stand-in for the desktop's settings portal, answering only the colour scheme: 1 is dark,
2 is light. It changes when a line holding the new number is written to its input. Run with a
Python that has PyGObject."""

import sys

from gi.repository import Gio, GLib

scheme = int(sys.argv[1])
PATH, NAME = "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Settings"
XML = f"""<node><interface name="{NAME}">
<method name="ReadAll"><arg type="as" direction="in"/><arg type="a{{sa{{sv}}}}" direction="out"/></method>
<method name="Read"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
<method name="ReadOne"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="out"/></method>
<signal name="SettingChanged"><arg type="s"/><arg type="s"/><arg type="v"/></signal>
<property name="version" type="u" access="read"/>
</interface></node>"""


def call(bus, sender, path, interface, method, args, invocation):
    value = GLib.Variant("u", scheme)
    if method == "ReadAll":
        found = {"org.freedesktop.appearance": {"color-scheme": value}}
        invocation.return_value(GLib.Variant("(a{sa{sv}})", (found,)))
    elif args[1] != "color-scheme":
        invocation.return_dbus_error("org.freedesktop.portal.Error.NotFound", "not set")
    elif method == "ReadOne":
        invocation.return_value(GLib.Variant("(v)", (value,)))
    else:
        invocation.return_value(GLib.Variant("(v)", (GLib.Variant("v", value),)))


def change(source, condition):
    global scheme
    line = source.readline()
    if not line:
        return False
    scheme = int(line)
    body = GLib.Variant("(ssv)", ("org.freedesktop.appearance", "color-scheme",
                                  GLib.Variant("u", scheme)))
    bus.emit_signal(None, PATH, NAME, "SettingChanged", body)
    return True


bus = Gio.bus_get_sync(Gio.BusType.SESSION)
bus.register_object(PATH, Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], call,
                    lambda *args: GLib.Variant("u", 2), None)
Gio.bus_own_name_on_connection(bus, "org.freedesktop.portal.Desktop", Gio.BusNameOwnerFlags.NONE,
                               lambda *args: print("ready", flush=True), None)
GLib.io_add_watch(sys.stdin, GLib.IO_IN | GLib.IO_HUP, change)
GLib.MainLoop().run()
