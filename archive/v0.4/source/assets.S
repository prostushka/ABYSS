.section .rodata
.balign 64
.global terrain
terrain:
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
.global navmap
navmap:
.incbin "nav.bin"
.balign 64
.global geometry
geometry:
.incbin "creatures.bin"
.balign 64
.global soundbank
soundbank:
.incbin "sound.bin"
