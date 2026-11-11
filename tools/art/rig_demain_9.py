"""Lie le GLB source en pose en T au squelette de Demain-9."""
import json
from pathlib import Path
import struct

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "assets/models/characters/source/demain_9_raw.glb"
OUTPUT = ROOT / "assets/models/characters/chr_demain_9_rig.glb"
FLOOR = -0.49530685
SCALE = 1.95 / (0.49865085 - FLOOR)


def smooth(low, high, values):
    fraction = np.clip((values - low) / (high - low), 0.0, 1.0)
    return fraction * fraction * (3.0 - 2.0 * fraction)


def skeleton():
    bones = [
        ("Hips", (0, 0.012, -0.022), None),
        ("Spine", (0, 0.088, -0.030), "Hips"),
        ("Spine2", (0, 0.200, -0.034), "Spine"),
        ("Neck", (0, 0.322, -0.034), "Spine2"),
        ("Head", (0, 0.379, -0.016), "Neck"),
    ]
    for side, sign in [("Left", 1), ("Right", -1)]:
        bones.extend([
            (side + "Arm", (sign * 0.109, 0.310, -0.030), "Spine2"),
            (side + "ForeArm", (sign * 0.215, 0.309, -0.033), side + "Arm"),
            (side + "Hand", (sign * 0.335, 0.319, -0.029), side + "ForeArm"),
            (side + "UpLeg", (sign * 0.056, 0.002, -0.032), "Hips"),
            (side + "Leg", (sign * 0.061, -0.218, -0.014), side + "UpLeg"),
            (side + "Foot", (sign * 0.048, -0.430, -0.026), side + "Leg"),
        ])
    return bones


def fit(points):
    return (np.asarray(points) - [0, FLOOR, 0]) * SCALE


def skin_weights(vertices, bone_ids):
    x, y, _ = vertices.T
    width = abs(x)
    arms = (y > 0.258) & (width > 0.085)
    head = (y > 0.337) & ~arms
    legs = y < 0.06
    torso = ~(arms | head | legs)
    result = np.zeros((len(vertices), len(bone_ids)), dtype=np.float32)

    def set_weights(mask, values):
        for name, value in values.items():
            result[mask, bone_ids[name]] = value[mask]

    shoulder = smooth(0.085, 0.147, width)
    elbow = smooth(0.185, 0.240, width)
    wrist = smooth(0.316, 0.350, width)
    leg = 1.0 - smooth(-0.085, 0.06, y)
    knee = 1.0 - smooth(-0.253, -0.182, y)
    ankle = 1.0 - smooth(-0.451, -0.403, y)
    for side, mask in [("Left", x >= 0.0), ("Right", x < 0.0)]:
        set_weights(arms & mask, {
            "Spine2": 1.0 - shoulder,
            side + "Arm": shoulder * (1.0 - elbow),
            side + "ForeArm": shoulder * elbow * (1.0 - wrist),
            side + "Hand": shoulder * elbow * wrist,
        })
        set_weights(legs & mask, {
            "Hips": 1.0 - leg,
            side + "UpLeg": leg * (1.0 - knee),
            side + "Leg": leg * knee * (1.0 - ankle),
            side + "Foot": leg * knee * ankle,
        })
    neck_blend = smooth(0.337, 0.372, y)
    head_blend = smooth(0.357, 0.393, y)
    set_weights(head, {"Spine2": 1.0 - neck_blend, "Neck": neck_blend * (1.0 - head_blend), "Head": neck_blend * head_blend})
    spine = smooth(0.064, 0.15, y)
    chest = smooth(0.155, 0.238, y)
    set_weights(torso, {"Hips": 1.0 - spine, "Spine": spine * (1.0 - chest), "Spine2": spine * chest})
    joints = np.argsort(-result, axis=1)[:, :4].astype("u1")
    selected = np.take_along_axis(result, joints, axis=1)
    quantized = np.rint(selected / selected.sum(axis=1, keepdims=True) * 65535).astype("<u2")
    quantized[:, 0] = 65535 - quantized[:, 1:].sum(axis=1)
    return joints, quantized


def main():
    raw = SOURCE.read_bytes()
    json_size = struct.unpack_from("<I", raw, 12)[0]
    gltf = json.loads(raw[20:20 + json_size])
    binary = bytearray(raw[28 + json_size:])
    mesh_node = next(node for node in gltf["nodes"] if "mesh" in node)
    bones = skeleton()
    ids = {name: index for index, (name, _, _) in enumerate(bones)}
    first_bone = len(gltf["nodes"])
    rest = {name: fit(point) for name, point, _ in bones}

    def append_data(array, component, shape, normalized=False):
        binary.extend(b"\x00" * (-len(binary) % 4))
        payload = array.tobytes()
        view = len(gltf["bufferViews"])
        gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(payload)})
        binary.extend(payload)
        accessor = {"bufferView": view, "componentType": component, "count": len(array), "type": shape}
        if normalized:
            accessor["normalized"] = True
        gltf["accessors"].append(accessor)
        return len(gltf["accessors"]) - 1

    primitive = gltf["meshes"][mesh_node["mesh"]]["primitives"][0]
    position = gltf["accessors"][primitive["attributes"]["POSITION"]]
    view = gltf["bufferViews"][position["bufferView"]]
    offset = view.get("byteOffset", 0) + position.get("byteOffset", 0)
    vertices = np.ndarray((position["count"], 3), dtype="<f4", buffer=binary, offset=offset,
                          strides=(view.get("byteStride", 12), 4))
    joints, weights = skin_weights(vertices, ids)
    vertices[:] = fit(vertices)
    position["min"] = vertices.min(axis=0).tolist()
    position["max"] = vertices.max(axis=0).tolist()
    del vertices
    primitive["attributes"]["JOINTS_0"] = append_data(joints, 5121, "VEC4")
    primitive["attributes"]["WEIGHTS_0"] = append_data(weights, 5123, "VEC4", True)

    matrices = np.repeat(np.eye(4, dtype="<f4")[None, ...], len(bones), axis=0)
    for index, (name, _, parent) in enumerate(bones):
        translation = rest[name] - rest.get(parent, np.zeros(3))
        node = {"name": name, "translation": translation.tolist()}
        children = [first_bone + i for i, (_, _, owner) in enumerate(bones) if owner == name]
        if children:
            node["children"] = children
        gltf["nodes"].append(node)
        matrices[index, 3, :3] = -rest[name]  # glTF stocke les matrices par colonnes.
    gltf["nodes"][0]["children"].append(first_bone)
    mesh_node.update(name="Demain9", skin=0)
    gltf["skins"] = [{"name": "Demain9", "skeleton": first_bone,
                      "joints": list(range(first_bone, first_bone + len(bones))),
                      "inverseBindMatrices": append_data(matrices, 5126, "MAT4")}]
    gltf["buffers"][0]["byteLength"] = len(binary)
    binary.extend(b"\x00" * (-len(binary) % 4))
    meta = json.dumps(gltf, separators=(",", ":")).encode()
    meta += b" " * (-len(meta) % 4)
    with OUTPUT.open("wb") as output:
        output.write(struct.pack("<4sII", b"glTF", 2, 28 + len(meta) + len(binary)))
        output.write(struct.pack("<I4s", len(meta), b"JSON"))
        output.write(meta)
        output.write(struct.pack("<I4s", len(binary), b"BIN\x00"))
        output.write(binary)


if __name__ == "__main__":
    main()
