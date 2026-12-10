--!nonstrict
-- Fixture layer: a fixed card at the bottom-left of every output.
local function render()
  layer.render(ui.row({
    width = 420,
    height = 96,
    paddingH = 16,
    paddingV = 14,
    radius = 16,
    fill = "surface_container/0.92",
    gap = 12,
    align = "center",
  }, {
    ui.box({ width = 48, height = 48, radius = 24, fill = "primary/0.9" }),
    ui.column({ gap = 4, justify = "center" }, {
      ui.label({
        text = "Ailunia plugin layer",
        fontSize = 18,
        fontWeight = "bold",
        color = "on_surface",
        maxLines = 1,
      }),
      ui.label({
        text = "layer.render - zui",
        fontSize = 13,
        color = "on_surface_variant",
        maxLines = 1,
      }),
    }),
  }))
end

render()
