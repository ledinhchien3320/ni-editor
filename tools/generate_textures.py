#!/usr/bin/env python3
"""Generates seamless paper/linen textures (assets/textures) from periodic noise."""
import json, os
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "textures")
N = 2048
rng = np.random.default_rng(11)

def periodic_noise(scale, aniso=(1.0, 1.0)):
    """Seamless noise: white noise low-passed in the Fourier domain (periodic by construction)."""
    w = rng.standard_normal((N, N))
    fy = np.fft.fftfreq(N)[:, None] * aniso[1]
    fx = np.fft.fftfreq(N)[None, :] * aniso[0]
    filt = np.exp(-(fx ** 2 + fy ** 2) * (scale ** 2))
    n = np.real(np.fft.ifft2(np.fft.fft2(w) * filt))
    return (n - n.mean()) / (n.std() + 1e-9)

def save(id_, label, rgb):
    img = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB")
    img.save(os.path.join(OUT, id_ + ".jpg"), quality=88)
    return {"id": id_, "label": label}

def tint(base, n):
    return np.stack([base[i] + n for i in range(3)], axis=-1)

def main():
    os.makedirs(OUT, exist_ok=True)
    fine = periodic_noise(300)
    mid = periodic_noise(60)
    low = periodic_noise(12)
    out = []
    out.append(save("paper-01", "Giấy trắng mịn", tint((247, 246, 243), fine * 2.2 + mid * 1.5)))
    out.append(save("paper-02", "Giấy ngà", tint((244, 237, 224), fine * 2.5 + mid * 2.0 + low * 1.5)))
    out.append(save("paper-03", "Giấy kraft", tint((196, 164, 126), fine * 6 + mid * 5 + low * 4)))
    linen = periodic_noise(300, (0.15, 1.0)) * 4 + periodic_noise(300, (1.0, 0.15)) * 4
    out.append(save("linen-01", "Vải lanh", tint((236, 230, 219), linen + mid)))
    wash = np.stack([low * 10, low * 6 + mid * 3, -low * 6], axis=-1)
    out.append(save("watercolor-01", "Màu nước hồng phấn", np.array([246, 228, 226]) + wash + fine[..., None] * 1.5))
    veins = np.abs(np.sin((np.arange(N)[None, :] / N * 2 * np.pi * 3) + low * 2.4 + mid * 0.6))
    marble = 245 - (1 - veins) ** 12 * 40 + fine * 1.5
    out.append(save("marble-01", "Đá cẩm thạch sáng", np.stack([marble, marble - 1, marble - 3], axis=-1)))
    out.append(save("paper-04", "Giấy xám nhạt", tint((226, 225, 222), fine * 2.5 + mid * 2)))
    json.dump(out, open(os.path.join(OUT, "index.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(len(out), "textures")

main()
