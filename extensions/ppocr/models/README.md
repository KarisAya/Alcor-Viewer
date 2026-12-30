# OCR models

The bundled weights are conversions of PaddlePaddle's PP-OCRv6 Medium
models. The following model cards identify the upstream revisions checked
for licensing and provenance. The original conversion revisions were not
recorded.

- [Detection](https://huggingface.co/PaddlePaddle/PP-OCRv6_medium_det_safetensors/tree/4236c2b61741a259c091fd879dcc4edc339e916c)
- [Recognition](https://huggingface.co/PaddlePaddle/PP-OCRv6_medium_rec_safetensors/tree/024cad6a831de75c2c3c26e711ba8c4a82ccd24b)

The models are distributed under Apache License 2.0. The full text is in
`licenses/ppocr/ppocr-models-apache-2.0.txt` under `share/Alcor-Viewer/`
or the macOS app's `Contents/Resources/`.

In each of `_det` and `_rec`, the converted ncnn network description is
`model.param` and the converted weights are `model.bin`. See the
[conversion script](https://github.com/KarisAya/PaddleOCR-ncnn-CPP/blob/v0.2.0/ocr_usage/convert_safetensors_to_ncnn.py).
The recognition dictionary `ppocr_keys.txt` lists the 18,710 entries from
the recognition model's `preprocessor_config.json`, one per line in order.
The plugin discovers models by these directory suffixes and filenames.

## SHA-256 of bundled files

Text files use LF for these checksums. Normalize CRLF to LF before checking
`model.param` or `ppocr_keys.txt` on Windows.

```text
a07508560579fc96f885ae6730e2f8cc53892fe4279a02883e9b717349f8f1fd  PP-OCRv6_medium_det/model.bin
35656c5e61b9cc5ce6ba4db22f040acf54a3b0c4243fb11f90bdd6ea4ff2b64f  PP-OCRv6_medium_det/model.param
cb1ae54c21aa27b5b5e1f076512d065603bcf0fbfd7f7da0594a425765cd24ef  PP-OCRv6_medium_rec/model.bin
a7353b3e09cd3427ce4362102d8251aa6a7f2f295d96b91d9a5cc2ed83f88018  PP-OCRv6_medium_rec/model.param
f950725a97cb6b1a6636d16784aa05720517686581fa8b680ed04f1530a6ab90  PP-OCRv6_medium_rec/ppocr_keys.txt
```
