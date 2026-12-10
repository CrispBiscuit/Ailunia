--!nonstrict
-- Fixture panel: a deterministic surface with no external data, used by the
-- headless golden gate in place of a data-dependent community panel.
local function card(title, value, accent)
  return ui.column({
    flexGrow = 1,
    paddingH = 14,
    paddingV = 12,
    radius = 12,
    fill = "surface_container_high/0.9",
    gap = 4,
  }, {
    ui.box({ width = 28, height = 4, radius = 2, fill = accent }),
    ui.label({ text = value, fontSize = 20, fontWeight = "bold", color = "on_surface", maxLines = 1 }),
    ui.label({ text = title, fontSize = 11, color = "on_surface_variant", maxLines = 1 }),
  })
end

local function render()
  panel.render(ui.column({
    width = 520,
    height = 360,
    paddingH = 20,
    paddingV = 18,
    radius = 18,
    fill = "surface/0.97",
    gap = 14,
  }, {
    ui.row({ align = "center", gap = 10 }, {
      ui.box({ width = 34, height = 34, radius = 10, fill = "primary/0.9" }),
      ui.column({ gap = 2 }, {
        ui.label({ text = "Ailunia fixture panel", fontSize = 18, fontWeight = "bold", color = "on_surface" }),
        ui.label({ text = "panel.render - deterministic golden", fontSize = 12, color = "on_surface_variant" }),
      }),
    }),
    ui.row({ gap = 10 }, {
      card("layers", "2", "primary"),
      card("surfaces", "17", "secondary"),
      card("backend", "zui", "tertiary"),
    }),
    ui.column({
      flexGrow = 1,
      radius = 12,
      fill = "surface_container/0.9",
      paddingH = 14,
      paddingV = 12,
      gap = 8,
    }, {
      ui.label({ text = "Plugin UI tree", fontSize = 13, fontWeight = "bold", color = "on_surface" }),
      ui.row({ gap = 8, align = "center" }, {
        ui.box({ width = 8, height = 8, radius = 4, fill = "primary" }),
        ui.label({ text = "labels, boxes, rows and columns", fontSize = 12, color = "on_surface_variant" }),
      }),
      ui.row({ gap = 8, align = "center" }, {
        ui.box({ width = 8, height = 8, radius = 4, fill = "secondary" }),
        ui.label({ text = "rendered through the zui backend", fontSize = 12, color = "on_surface_variant" }),
      }),
      ui.row({ gap = 8, align = "center" }, {
        ui.box({ width = 8, height = 8, radius = 4, fill = "tertiary" }),
        ui.label({ text = "no external data or thumbnails", fontSize = 12, color = "on_surface_variant" }),
      }),
    }),
  }))
end

render()
