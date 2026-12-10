--!nonstrict
-- Fixture desktop widget: a fixed card centred on the output.
local function render()
  desktopWidget.render(ui.column({
    width = 360,
    height = 160,
    paddingH = 18,
    paddingV = 16,
    radius = 18,
    fill = "surface_container/0.92",
    gap = 6,
    justify = "center",
  }, {
    ui.label({
      text = "Ailunia desktop widget",
      fontSize = 20,
      fontWeight = "bold",
      color = "on_surface",
      maxLines = 1,
    }),
    ui.label({
      text = "desktopWidget.render - zui",
      fontSize = 14,
      color = "on_surface_variant",
      maxLines = 1,
    }),
    ui.row({ gap = 8, align = "center" }, {
      ui.box({ width = 10, height = 10, radius = 5, fill = "primary" }),
      ui.box({ width = 10, height = 10, radius = 5, fill = "secondary" }),
      ui.box({ width = 10, height = 10, radius = 5, fill = "tertiary" }),
    }),
  }))
end

function update()
  render()
end

render()
