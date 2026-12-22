"""Turns the public Spleeter and Basic Pitch models into the small files Sample Lab loads.

You only need this if you want to remake assets/models. It needs numpy, tensorflow-cpu and onnx.

    python tools/export_models.py <spleeter 4stems folder> <nmp.onnx> assets/models [reference folder]

Spleeter 4stems: https://github.com/deezer/spleeter/releases/tag/v1.4.0 (MIT)
Basic Pitch:     https://pypi.org/project/basic-pitch 0.4.0 (Apache 2.0)

File layout (little endian): "MSGW", then int32 tensor count, then for each tensor:
int32 kind (0 float, 1 int8 with one float scale per last-axis entry), int32 rank, int32 sizes..., scales, data.
"""
import struct, sys
import numpy as np


def write(path, tensors):
    with open(path, "wb") as f:
        f.write(b"MSGW" + struct.pack("<i", len(tensors)))
        for a, small in tensors:
            f.write(struct.pack("<ii", int(small), a.ndim) + struct.pack(f"<{a.ndim}i", *a.shape))
            if small:
                scale = np.maximum(np.abs(a).reshape(-1, a.shape[-1]).max(0), 1e-12) / 127.0
                f.write(scale.astype("<f4").tobytes())
                f.write(np.clip(np.round(a / scale), -127, 127).astype(np.int8).tobytes())
            else:
                f.write(a.astype("<f4").tobytes())


def export_spleeter(folder, out, ref):
    import tensorflow as tf
    r = tf.train.load_checkpoint(folder)
    get = lambda base, i, leaf: r.get_tensor(f"{base}{'_' + str(i) if i else ''}/{leaf}").astype(np.float32)
    for s, name in enumerate(["vocals", "drums", "bass", "other"]):
        t, bn = [], []
        for i in range(12):
            k = s * 12 + i
            g, b, m, v = (get("batch_normalization", k, x) for x in ("gamma", "beta", "moving_mean", "moving_variance"))
            scale = g / np.sqrt(v + 1e-3)
            bn.append((scale, b - m * scale))
        for i in range(6):   # down: kernel h, w, in, out
            t += [(get("conv2d", s * 7 + i, "kernel"), True), (get("conv2d", s * 7 + i, "bias"), False), (bn[i][0], False), (bn[i][1], False)]
        for i in range(6):   # up: kernel h, w, out, in
            t += [(get("conv2d_transpose", s * 6 + i, "kernel"), True), (get("conv2d_transpose", s * 6 + i, "bias"), False),
                  (bn[6 + i][0], False), (bn[6 + i][1], False)]
        t += [(get("conv2d", s * 7 + 6, "kernel"), False), (get("conv2d", s * 7 + 6, "bias"), False)]
        write(f"{out}/{name}.msgw", t)
        if ref:
            rng = np.random.default_rng(5)
            x = (rng.random((1, 512, 1024, 2)) ** 4 * 60 * np.linspace(1, 0.02, 1024)[None, None, :, None]).astype(np.float32)
            act, h, skips = tf.nn.elu, tf.constant(x), []
            w = [a for a, _ in t]
            for i in range(6):
                c = tf.nn.conv2d(h, w[i * 4], 2, "SAME") + w[i * 4 + 1]
                skips.append(c)
                h = act(c * w[i * 4 + 2] + w[i * 4 + 3])
            h = skips[5]
            for i in range(6):
                k = w[24 + i * 4]
                sh = h.shape
                h = act(tf.nn.conv2d_transpose(h, k, [1, sh[1] * 2, sh[2] * 2, k.shape[2]], 2, "SAME") + w[25 + i * 4])
                h = h * w[26 + i * 4] + w[27 + i * 4]
                if i < 5: h = tf.concat([skips[4 - i], h], -1)
            y = tf.sigmoid(tf.nn.conv2d(h, w[48], 1, "SAME", dilations=2) + w[49]) * x
            x.astype("<f4").tofile(f"{ref}/unet_in.bin"); y.numpy().astype("<f4").tofile(f"{ref}/unet_{name}.bin")


def export_pitch(path, out, ref):
    import onnx
    from onnx import numpy_helper
    a = {i.name: numpy_helper.to_array(i) for i in onnx.load(path).graph.initializer}
    def find(end, shape=None):
        hits = [v for k, v in a.items() if k.endswith(end) and (shape is None or v.shape == shape)]
        assert len(hits) == 1, (end, len(hits))
        return hits[0]
    names = [("const_fold_opt__655",), ("const_fold_opt__664",), ("const_fold_opt__734",), ("cq_t2010v2_1/Sqrt",),
             ("FusedBatchNormV3",), ("FusedBatchNormV31",),
             ("const_fold_opt__727",), ("model_1/conv2d_1/Conv2D",), ("const_fold_opt__710",), ("contours-reduced/BiasAdd/ReadVariableOp",),
             ("const_fold_opt__738",), ("conv2d_2/BiasAdd/ReadVariableOp",), ("const_fold_opt__702",), ("conv2d_3/BiasAdd/ReadVariableOp",),
             ("const_fold_opt__707",), ("model_1/conv2d_4/Conv2D",), ("const_fold_opt__680",), ("conv2d_5/BiasAdd/ReadVariableOp",)]
    write(f"{out}/notes.msgw", [(np.atleast_1d(np.squeeze(find(*n))) if i < 6 else np.atleast_1d(find(*n)), False) for i, n in enumerate(names)])
    if ref:
        import onnxruntime as ort
        t = np.arange(43844) / 22050
        x = sum(np.sin(2 * np.pi * f * t) * (t > s) * np.exp(-2 * np.maximum(t - s, 0)) for f, s in [(261.63, .1), (329.63, .5), (392.0, .9), (110.0, .1)]).astype(np.float32) * 0.2
        res = ort.InferenceSession(path).run(None, {"serving_default_input_2:0": x[None, :, None]})
        x.tofile(f"{ref}/bp_in.bin")
        for n, y in zip(("onsets", "notes", "contours"), res): y.astype("<f4").tofile(f"{ref}/bp_{n}.bin"); print(n, y.shape, y.max())


if __name__ == "__main__":
    ref = sys.argv[4] if len(sys.argv) > 4 else None
    export_pitch(sys.argv[2], sys.argv[3], ref)
    export_spleeter(sys.argv[1], sys.argv[3], ref)
