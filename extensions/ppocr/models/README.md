# OCR models

The bundled detection and recognition weights are converted from PaddlePaddle's
PP-OCRv6 Medium models. Their source model cards are:

- Detection: <https://huggingface.co/PaddlePaddle/PP-OCRv6_medium_det_safetensors>
- Recognition: <https://huggingface.co/PaddlePaddle/PP-OCRv6_medium_rec_safetensors>

The models are distributed under Apache License 2.0. The full license text is included in the application's `share/Alcor-Viewer/licenses/ppocr/` directory as `ppocr-models-apache-2.0.txt`.

The `_det` directory contains `model.bin` and `model.param`. The `_rec`
directory also contains `ppocr_keys.txt`. The plugin discovers model
directories by these suffixes and filenames.
