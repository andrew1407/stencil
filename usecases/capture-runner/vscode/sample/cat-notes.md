# Cat sketch notes

Every picture in `photos/` gets two marks, the left ear
and the jaw, and a warmer tone. The script sits beside
the notes as a `stencil` fence:

```stencil
# Mark the ear and the jaw, warm it up.
@source photos/:
    @crop 6%
    @filter sepia
    @use %
    @use line #facc15 4px solid
    @line (29,35) (32,5) (43,23)
    @use line #4ade80 3px dashed
    @line (23,53) (31,76) (50,84) (69,76) (77,53)
    @save out/
```

Copy it out to `frame-all.stc` and run
`stencil --script frame-all.stc`.
