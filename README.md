# Arcesso

Lightweight Wayland launcher (GTK4 + gtk4-layer-shell + Lua config).  
Latin: *arcesso* — to summon/call forth.

## Build
```bash
meson setup build
ninja -C build
sudo ninja -C build install
```

## Config
`~/.config/arcesso/config.lua` (auto-created on first run):
```lua
return {
  prompt = '> ',
  placeholder = 'Search...',
  font = 'JetBrainsMono Nerd Font 12',
  width = 620, height = 460, radius = 14, pad = 18,
  bg = 'rgba(20,12,30,0.96)', fg = '#ece3ff', selection = 'rgba(192,132,252,0.16)',
  accent = '#c084fc', border = '#3b2a55', muted = '#9c8ab8',
}
```
