/* Generated host-side raster, stored directly in read-only firmware data. */
.section .rodata.wallpaper,"a"
.balign 2
.global tron_wallpaper_rgb565
.type tron_wallpaper_rgb565,@object
tron_wallpaper_rgb565:
    .incbin "build/pegcpp/wallpaper.rgb565"
.size tron_wallpaper_rgb565, .-tron_wallpaper_rgb565
