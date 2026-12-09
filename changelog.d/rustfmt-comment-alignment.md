- **rustfmt: eight comments back at statement indentation (issue #60).**
  rustfmt lines a standalone comment up with a trailing comment on the line
  above, so in five crates formatted by batches 8 to 14 (and three spots
  already formatted that way upstream) a comment about the next statement
  read as part of the previous one. Each now has a blank line before it and
  sits at the indentation of the code it describes. Comments and blank lines
  only.
