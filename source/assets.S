.section .rodata
.balign 64
.global terrain
terrain:
.incbin "floor.bin"
.global dashboard
dashboard:
.incbin "panel.bin"
.global port
port:
.incbin "port.bin"
.global glyph
glyph:
.incbin "font.bin"

.global sea
sea:
.incbin "sea.bin"
