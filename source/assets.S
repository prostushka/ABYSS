.section .rodata
.balign 64
.global shelf_terrain
shelf_terrain:
.incbin "floor.bin"
.global dashboard
dashboard:
.incbin "panel.bin"
.global glyph
glyph:
.incbin "font.bin"

.global sea
sea:
.incbin "sea.bin"
.balign 64
.global shelf_nav
shelf_nav:
.incbin "nav.bin"
.balign 64
.global geometry
geometry:
.incbin "creatures.bin"
.balign 64
.global soundbank
soundbank:
.incbin "sound.bin"

.balign 64
.global sectors
sectors:
.incbin "sectors.bin"
.balign 64
.global radio_data
radio_data:
.incbin "radio.bin"
