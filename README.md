# Device pictures

Pictures of the Bluetooth devices the component recognises, shown on the device cards of the XZG web UI.
This branch holds only pictures, no code.

## Add a picture

1. Find a good picture of the device with a transparent background.
2. Make it a **400 x 400 PNG**, transparent background, the device centred, its longer side about 368 px.
3. Name it as the model on the device card, with `-` instead of spaces and other special characters:
   `LYWSD03MMC.png`, `Mi-Scale.png`.
4. Upload it to [`devices/`](devices) of the branch `images` (a pull request to `images`). The list below is
   updated automatically, do not edit it.

A replaced picture is checked against the previous one: if it fails a check the previous one passed (size,
transparency, size and position of the device, file size), the previous file is restored. What a script cannot see
(soft picture, ragged edge) is written by hand into `notes` of the file in [`status.json`](status.json); it marks the
picture ⚠️ and goes away when the picture is replaced.

No firmware update is needed: the browser loads the picture the next time the page is opened.

## Devices

<!-- list:start -->
✅ picture is there (45) · ⚠️ there, but something is wrong (12) · ❌ no picture (12)

| Model | Picture |
|---|:---:|
| CGC1 | ⚠️ |
| CGD1 | ⚠️ |
| CGDK2 | ✅ |
| CGDK3 | ✅ |
| CGG1 | ✅ |
| CGG3 | ✅ |
| CGH1 | ✅ |
| CGPR1 | ✅ |
| ES3 | ✅ |
| GCLS002 | ❌ |
| HHCCJCY01 | ✅ |
| HHCCPOT002 | ✅ |
| HS1BB | ✅ |
| iTAG | ❌ |
| JQJCY01YM | ✅ |
| JTYJGD03MI | ✅ |
| K9B-1BTN | ✅ |
| K9B-2BTN | ✅ |
| K9B-3BTN | ✅ |
| K9BB-1BTN | ✅ |
| KS1 | ✅ |
| KS1BP | ✅ |
| KS2BB | ✅ |
| LYWSD02 | ✅ |
| LYWSD02MMC | ✅ |
| LYWSD03MMC | ⚠️ |
| LYWSDCGQ | ✅ |
| MCCGQ02HL | ✅ |
| MHO-C303 | ✅ |
| MHOC401 | ✅ |
| Mi Body Composition Scale | ⚠️ |
| Mi Scale | ⚠️ |
| MJTZC01YM | ⚠️ |
| MJTZC02YM | ⚠️ |
| MJTZC03YM | ✅ |
| MJTZC05YM | ✅ |
| MJWSD05MMC | ✅ |
| MJWSD06MMC | ✅ |
| MJWSD07MMC | ✅ |
| MJYD02YLA | ✅ |
| MJZNZ018H | ✅ |
| MMC-T201-1 | ✅ |
| MMC-W505 | ❌ |
| MS1BB | ⚠️ |
| MUE4094RT | ❌ |
| PS1BB | ✅ |
| PTX | ✅ |
| PTX-F1 | ✅ |
| RS1BB | ✅ |
| RTCGQ02LM | ✅ |
| SJWS01LM | ✅ |
| Stratos | ❌ |
| V-SK152 | ❌ |
| WX08ZM | ⚠️ |
| XMMF01JQD | ✅ |
| XMOSB01XS | ✅ |
| XMPIRO2SXS | ✅ |
| XMWS01XS | ✅ |
| XMWSDJ04MMC | ⚠️ |
| XMWXKG01LM | ✅ |
| XMWXKG01YL | ⚠️ |
| YEE-RC | ❌ |
| YLAI003 | ⚠️ |
| YLKG08YL | ❌ |
| YLYB01YL-BHFRC | ❌ |
| YLYK01YL-FANCL | ❌ |
| YLYK01YL-VENFAN | ❌ |
| YM-K1501 | ✅ |
| YM-K1501EU | ❌ |

<details><summary>What is wrong with ⚠️</summary>

- CGC1: small source, soft
- CGD1: small source, soft
- LYWSD03MMC: small source, soft
- Mi Body Composition Scale: small source, soft
- Mi Scale: small source, soft
- MJTZC01YM: small source, soft
- MJTZC02YM: small source, soft
- MS1BB: small source, soft
- WX08ZM: small source, soft
- XMWSDJ04MMC: small source, soft
- XMWXKG01YL: small source, soft
- YLAI003: small source, soft

</details>
<!-- list:end -->

The pictures show third party products; the rights stay with their owners.
