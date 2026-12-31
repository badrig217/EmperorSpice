#!/usr/bin/env python3
"""Converts Real-ESRGAN's realesr-general-x4v3 to ncnn, for the HD movies (EmperorLauncher/MovieWorkshop.cpp).

The official ncnn package has no "general" model. This script writes one from the two official files:

  https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesr-general-x4v3.pth
  https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesr-general-wdn-x4v3.pth

Both are mixed half and half (Real-ESRGAN's "denoise strength" 0.5). The 4x result is scaled down to 2x
inside the network (Lanczos-3), because the movies only need 2x and big PNGs cost time. So call it with "-s 2".

  python3 convert_model.py realesr-general-x4v3.pth realesr-general-wdn-x4v3.pth ../../hdtools/models
"""
import collections, io, math, pathlib, pickle, struct, sys, zipfile
import numpy as np

NAME = "emperorspice-general-x2"


def load(path):
    """Reads a PyTorch file without PyTorch (plain float tensors only)."""
    z = zipfile.ZipFile(path)
    root = z.namelist()[0].split("/")[0]

    class Unpickler(pickle.Unpickler):
        def persistent_load(self, pid):
            return np.frombuffer(z.read(f"{root}/data/{pid[2]}"), np.float32)

        def find_class(self, module, name):
            if name == "_rebuild_tensor_v2":
                return lambda data, offset, size, *_: data[offset:offset + int(np.prod(size))].reshape(size)
            if name == "OrderedDict":
                return collections.OrderedDict
            if name == "FloatStorage":
                return name
            raise ValueError(f"unexpected {module}.{name} in {path}")

    return Unpickler(io.BytesIO(z.read(root + "/data.pkl"))).load()["params"]


def main():
    a, b = load(sys.argv[1]), load(sys.argv[2])
    out = pathlib.Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)
    weights = {k: a[k] * 0.5 + b[k] * 0.5 for k in a}
    layers, data = [], bytearray()

    def add(kind, name, ins, outs, params=""):
        layers.append(f"{kind:<24} {name:<16} {len(ins)} {len(outs)} {' '.join(ins + outs)} {params}".rstrip())

    def half(w):  # ncnn weight block stored as float16, padded to 4 bytes
        raw = w.astype("<f2").tobytes()
        data.extend(struct.pack("<I", 0x01306B47) + raw + b"\0" * (-len(raw) % 4))

    def full(w):
        data.extend(w.astype("<f4").tobytes())

    add("Input", "in", [], ["data"])
    add("Split", "split", ["data"], ["skip", "x"])
    x = "x"
    for i in range(1 + max(int(k.split(".")[1]) for k in weights)):
        w = weights[f"body.{i}.weight"]
        if w.ndim == 4:
            add("Convolution", f"conv{i}", [x], [f"b{i}"], f"0={w.shape[0]} 1=3 4=1 5=1 6={w.size}")
            half(w)
            full(weights[f"body.{i}.bias"])
        else:
            add("PReLU", f"prelu{i}", [x], [f"b{i}"], f"0={w.size}")
            full(w)
        x = f"b{i}"
    add("PixelShuffle", "shuffle", [x], ["detail"], "0=4")
    add("Interp", "enlarge", ["skip"], ["base"], "0=1 1=4.0 2=4.0")
    add("BinaryOp", "add", ["detail", "base"], ["x4"])
    # Lanczos-3 at exactly 2:1 has 12 taps: first across, then down.
    # A plain 3x3-colour convolution, since the program knows no depthwise one.
    t = np.array([(i - 5.5) / 2 for i in range(12)])
    taps = 3 * np.sin(math.pi * t) * np.sin(math.pi * t / 3) / (math.pi * t) ** 2
    taps = np.einsum("oi,k->oik", np.eye(3), taps / taps.sum())
    add("Convolution", "narrow", ["x4"], ["x4n"], "0=3 1=12 11=1 3=2 13=1 4=5 14=0 6=108")
    full(np.zeros(1))  # 0 = float32 weights follow
    full(taps)
    add("Convolution", "lower", ["x4n"], ["output"], "0=3 1=1 11=12 3=1 13=2 4=0 14=5 6=108")
    full(np.zeros(1))
    full(taps)

    blobs = 0
    for line in layers:
        blobs += int(line.split()[3])
    (out / f"{NAME}.param").write_text("7767517\n%d %d\n%s\n" % (len(layers), blobs, "\n".join(layers)), newline="\n")
    (out / f"{NAME}.bin").write_bytes(bytes(data))
    print(f"{NAME}: {len(layers)} layers, {len(data)} bytes")


if __name__ == "__main__":
    main()
