"""
export_mlp.py - write a trained network as a .pkmlp file for pk::Mlp (cpp_pi_kiosk_render_library).

From a torch checkpoint, naming the Linear layers in order and their activations:

    python export_mlp.py brain.pt brain.pkmlp --layers actor.0 actor.2 heads --acts swish swish none

or with a preset (soccer: python_soccer_league's actor, 432 -> 512 -> 512 swish -> 21 logits):

    python export_mlp.py runs\\desktop\\latest.pt soccer.pkmlp --preset soccer

From numpy (.npz with w0, b0, w1, b1, ... as out x in weights):

    python export_mlp.py net.npz net.pkmlp --acts swish swish none

The checkpoint's state dict is found under "model" (python_soccer_league's save_policy) or at the
top level. Needs numpy (and torch for .pt files).
"""
import argparse
import struct
import sys

import numpy as np

ACTS = {"none": 0, "linear": 0, "swish": 1, "silu": 1, "relu": 2, "tanh": 3}
PRESETS = {"soccer": (["actor.0", "actor.2", "heads"], ["swish", "swish", "none"])}


def from_torch(path, names):
    import torch
    ck = torch.load(path, map_location="cpu", weights_only=True)
    sd = ck.get("model", ck) if isinstance(ck, dict) else ck
    layers = []
    for n in names:
        if n + ".weight" not in sd:
            keys = sorted(k[:-7] for k in sd if k.endswith(".weight"))
            sys.exit("%s has no layer %s (it has: %s)" % (path, n, ", ".join(keys)))
        layers.append((sd[n + ".weight"].float().numpy(), sd[n + ".bias"].float().numpy()))
    return layers


def from_npz(path):
    z = np.load(path)
    layers, i = [], 0
    while "w%d" % i in z:
        layers.append((z["w%d" % i], z["b%d" % i]))
        i += 1
    if not layers:
        sys.exit("%s has no w0/b0 arrays" % path)
    return layers


def write(path, layers, acts):
    if len(acts) != len(layers):
        sys.exit("%d layers but %d activations" % (len(layers), len(acts)))
    with open(path, "wb") as f:
        f.write(b"PKMLP1\0\0")
        f.write(struct.pack("<I", len(layers)))
        prev = None
        for (w, b), act in zip(layers, acts):
            w = np.ascontiguousarray(w, dtype="<f4")
            b = np.ascontiguousarray(b, dtype="<f4")
            out, inp = w.shape
            if b.shape != (out,):
                sys.exit("a bias of shape %s for weights %s" % (b.shape, w.shape))
            if prev is not None and prev != inp:
                sys.exit("a layer takes %d inputs but the one before gives %d" % (inp, prev))
            f.write(struct.pack("<III", inp, out, ACTS[act]))
            f.write(w.tobytes())
            f.write(b.tobytes())
            prev = out
    sizes = [layers[0][0].shape[1]] + [w.shape[0] for w, _ in layers]
    print("wrote %s: %s (%s)" % (path, " -> ".join(map(str, sizes)), ", ".join(acts)))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("src", help="a torch .pt checkpoint or a numpy .npz")
    p.add_argument("dst", help="the .pkmlp file to write")
    p.add_argument("--layers", nargs="+", help="Linear layer names in order (torch)")
    p.add_argument("--acts", nargs="+", choices=sorted(ACTS), help="activation after each layer")
    p.add_argument("--preset", choices=sorted(PRESETS))
    a = p.parse_args()
    names, acts = a.layers, a.acts
    if a.preset:
        names, acts = names or PRESETS[a.preset][0], acts or PRESETS[a.preset][1]
    if a.src.endswith(".npz"):
        layers = from_npz(a.src)
    else:
        if not names:
            sys.exit("say which layers: --layers ... or --preset soccer")
        layers = from_torch(a.src, names)
    write(a.dst, layers, acts or ["swish"] * (len(layers) - 1) + ["none"])


if __name__ == "__main__":
    main()
