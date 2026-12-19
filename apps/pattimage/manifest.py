"""Project structure checks shared by Hub and Pattimage before pixel decoding."""

import json


def check_size(w, h):
    if (
        type(w) is not int
        or type(h) is not int
        or not (0 < w <= 16384 and 0 < h <= 16384 and w * h <= 32_000_000)
    ):
        raise ValueError("Invalid dimensions or image exceeds the 32 MP working limit.")


def read_manifest(archive):
    if archive.getinfo("document.json").file_size > 8 * 1024**2:
        raise ValueError("Oversized manifest")
    data = json.loads(archive.read("document.json"))
    if not isinstance(data, dict) or type(data.get("version")) is not int or data["version"] != 1:
        raise ValueError("Unknown project version")
    size = data.get("size")
    if not isinstance(size, list) or len(size) != 2:
        raise ValueError("Invalid canvas size")
    check_size(*size)
    layers = data.get("layers")
    required = {"name", "image", "mask"}
    if not isinstance(layers, list) or not all(
        isinstance(layer, dict) and required.issubset(layer) for layer in layers
    ):
        raise ValueError("Invalid or incomplete layer list")
    return data
