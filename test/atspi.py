"""A stand-in screen reader (AT-SPI): prints the application's accessibility tree, or activates
the node of a given name. Run with a Python that has PyGObject."""

import sys

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi  # noqa: E402

STATES = ("CHECKED", "SELECTED", "EXPANDED", "FOCUSED", "BUSY")


def walk(node, depth=0):
    yield depth, node
    for i in range(node.get_child_count()):
        yield from walk(node.get_child_at_index(i), depth + 1)


def line(node):
    states = node.get_state_set()
    said = [s.lower() for s in STATES if states.contains(getattr(Atspi.StateType, s))]
    parts = [node.get_role_name(), repr(node.get_name() or "")]
    if description := node.get_description():
        parts.append(f"hint={description!r}")
    if actions := node.get_action_iface():
        said += [f"does={actions.get_action_name(i)}" for i in range(actions.get_n_actions())]
    return " ".join(parts + said)


for depth, node in walk(Atspi.get_desktop(0)):
    if len(sys.argv) == 1:
        print("  " * depth + line(node))
    elif node.get_name() == sys.argv[1] and (action := node.get_action_iface()):
        action.do_action(0)
        sys.exit()
if len(sys.argv) > 1:
    print("\n".join(line(n) for _, n in walk(Atspi.get_desktop(0))), file=sys.stderr)
    sys.exit(f"nothing to activate named {sys.argv[1]!r}")
