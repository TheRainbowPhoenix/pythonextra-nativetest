/* Generated host-side raster, stored directly in read-only firmware data. */
.section .rodata.wallpaper,"a"
.balign 4
.global tron_wallpaper_tiles
.type tron_wallpaper_tiles,@object
tron_wallpaper_tiles:
    .incbin "build/pegcpp/wallpaper.tiles"
.size tron_wallpaper_tiles, .-tron_wallpaper_tiles
