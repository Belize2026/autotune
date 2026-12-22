# The big book of 135 plugins

This folder makes the PDF catalogue.

1. `words.txt` has the text for each plugin. `w:` is what it does, `1:` to `3:` are the steps, `t:` is the secret move. Names between stars become bold.
2. Make the pictures: run `FxTests pictures` and the other test programs, so one folder has every `window ... .png`. Then run `FxTests pictures catalogue` to write `catalogue.json` into it.
3. Put the Rubik font here: `npm pack @fontsource-variable/rubik`, and unpack it into `font/`.
4. In this folder, set `MSG_PICTURES` to the full path of the picture folder. Run `python3 check.py`, `python3 book.py` and `node print.js`.
