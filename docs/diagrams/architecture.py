"""Architecture diagram of xzg_ble_component, drawn with open-diagram (https://github.com/lukendeasy/open-diagram).
Regenerate: pip install open-diagram (Python >= 3.10); python3 docs/diagrams/architecture.py
Writes architecture.svg next to this script (no browser needed)."""
import os
from open_diagram import Diagram, Panel, Tiles, Theme

# Phone-friendly: one narrow column, large text, opaque white background.
T = Theme(title=24, subtitle=16, panel_title=19, panel_sub=15, tile=17, tile_sub=15, body=15, small=15, legend=15, min_text=14)
def P(title, items, sub=None):
    return Panel(title, Tiles(items, cols=1), sub=sub)

d = Diagram("xzg_ble_component", subtitle="Proxy and parser, each optional", theme=T, legend=False, routing="orthogonal")
(ha, app), (proxy, parse), (nimble,) = d.rows([
    [P("Home Assistant", ["ESPHome API"]), P("Your app", ["Network", "Settings, UI"])],
    [P("Proxy", ["API server task", "Filter, batching", "GATT client"], sub="xzg_ble_proxy_start()"),
     P("Parser", ["Decoders", "Devices, presence", "MQTT discovery", "REST, browser", "Callback"], sub="xzg_ble_start()")],
    [P("NimBLE host", ["BLE scan"])],
], col_gap=36, gap=56, valign="top")
d.link(ha, proxy, label="TCP 6053")
d.link(app, proxy); d.link(app, parse)
d.link(nimble, proxy, start="top", end="bottom"); d.link(nimble, parse, start="top", end="bottom")
d.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "architecture"), png=False)
