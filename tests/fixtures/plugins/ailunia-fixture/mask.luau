--!nonstrict
-- Wallpaper-mask fixture: paints an opaque card, then erases a rounded hole
-- through it with noctalia.setWallpaperMask (DestinationOut).
local function applyMask()
  local outputs = noctalia.outputs()
  local output = outputs and outputs[1]
  local wallpaper = noctalia.getenv("AILUNIA_MASK_WALLPAPER")
  if output == nil or wallpaper == nil or wallpaper == "" then
    return
  end
  noctalia.setWallpaperMask(output.name, {
    path = noctalia.pluginDir() .. "/mask.png",
    wallpaperPath = wallpaper,
  })
end

local function render()
  desktopWidget.render(ui.column({
    width = 520,
    height = 380,
    paddingH = 22,
    paddingV = 18,
    radius = 22,
    fill = "surface_container/0.98",
    gap = 8,
    justify = "center",
  }, {
    ui.label({
      text = "Wallpaper mask",
      fontSize = 22,
      fontWeight = "bold",
      color = "on_surface",
      maxLines = 1,
    }),
    ui.label({
      text = "DestinationOut cuts a hole in this card",
      fontSize = 14,
      color = "on_surface_variant",
      maxLines = 1,
    }),
    ui.box({ width = 220, height = 6, radius = 3, fill = "primary" }),
  }))
end

function update()
  render()
  applyMask()
end

render()
applyMask()
