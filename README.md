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
  prompt = '❯  ',
  placeholder = 'Search apps...',
  font = 'JetBrainsMono Nerd Font 13',
  width = 680, height = 520, radius = 18, icons = true,
  bg = 'rgba(20,12,30,0.94)', fg = '#ece3ff',
  selection = 'rgba(192,132,252,0.18)',
  accent = '#c084fc', border = '#3b2a55', muted = '#9c8ab8',
}
```
