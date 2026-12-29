#!/usr/bin/env python3
"""生成游戏内置的占位音频（resources/sounds/*.wav）。

Gitee 上的新版界面引用了 8 个音频资源，但原仓库没有附带对应的 wav 文件，
缺少这些文件时 Qt 资源编译会直接失败。本脚本只使用 Python 标准库合成
简单的 8-bit 风格音效和一段可循环的背景音乐，便于项目开箱即用；
如果要换成正式素材，直接用同名 wav 覆盖 resources/sounds/ 下的文件即可。

用法：python tools/generate_sounds.py
输出：22050 Hz、16 位、单声道 PCM WAV
"""
from __future__ import annotations

import math
import random
import wave
from pathlib import Path

SAMPLE_RATE = 22050
TWO_PI = 2.0 * math.pi
OUT_DIR = Path(__file__).resolve().parent.parent / "resources" / "sounds"


def write_wav(name: str, samples: list[float], peak: float = 0.8) -> None:
    """把浮点采样（范围约 -1..1）归一化到指定峰值后写成 16 位单声道 WAV。"""
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    biggest = max((abs(v) for v in samples), default=1.0) or 1.0
    scale = peak * 32767.0 / biggest
    pcm = [max(-32768, min(32767, int(round(v * scale)))) for v in samples]
    path = OUT_DIR / name
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        wav.writeframes(b"".join(int(v).to_bytes(2, "little", signed=True) for v in pcm))
    print(f"{path.name}: {len(pcm) / SAMPLE_RATE:.2f}s, {path.stat().st_size} bytes")


def silence(seconds: float) -> list[float]:
    return [0.0] * int(SAMPLE_RATE * seconds)


def mix_into(buffer: list[float], start_seconds: float, samples: list[float], gain: float = 1.0) -> None:
    start = int(SAMPLE_RATE * start_seconds)
    for i, value in enumerate(samples):
        if start + i >= len(buffer):
            break
        buffer[start + i] += value * gain


def tone(
    freq: float,
    seconds: float,
    *,
    frequency_end: float | None = None,
    harmonics: tuple[tuple[float, float], ...] = ((1, 1.0), (2, 0.22), (3, 0.07)),
    attack: float = 0.006,
    decay: float = 4.0,
    release: float = 0.04,
    vibrato: float = 0.0,
) -> list[float]:
    """合成一个带包络的乐音；frequency_end 不为空时做线性滑音。"""
    count = int(SAMPLE_RATE * seconds)
    out: list[float] = []
    phase = 0.0
    end_freq = freq if frequency_end is None else frequency_end
    for i in range(count):
        t = i / SAMPLE_RATE
        progress = i / max(1, count - 1)
        current = freq + (end_freq - freq) * progress
        if vibrato:
            current *= 1.0 + vibrato * math.sin(TWO_PI * 5.2 * t)
        phase += TWO_PI * current / SAMPLE_RATE
        value = sum(amp * math.sin(phase * multiple) for multiple, amp in harmonics)
        env = min(1.0, t / max(attack, 1e-6)) * math.exp(-decay * t)
        tail = max(1, int(SAMPLE_RATE * release))
        if i >= count - tail:
            env *= (count - 1 - i) / tail
        out.append(value * env)
    return out


def pluck(freq: float, seconds: float, gain: float = 1.0) -> list[float]:
    return [v * gain for v in tone(freq, seconds, decay=7.0, attack=0.004, release=0.05)]


def build_effects() -> dict[str, list[float]]:
    effects: dict[str, list[float]] = {}

    # 普通消除：一声明亮的上行双音
    buf = silence(0.22)
    mix_into(buf, 0.0, tone(880.0, 0.18, decay=9.0), 0.8)
    mix_into(buf, 0.0, tone(1320.0, 0.18, decay=12.0, attack=0.01), 0.28)
    mix_into(buf, 0.06, tone(1760.0, 0.14, decay=14.0), 0.22)
    effects["match.wav"] = buf

    # 连锁：快速上行的三连音
    buf = silence(0.34)
    for i, f in enumerate((783.99, 987.77, 1174.66)):
        mix_into(buf, i * 0.075, tone(f, 0.22, decay=8.0), 0.75)
    effects["combo.wav"] = buf

    # 特殊宝石：带颤音的闪烁滑音
    buf = silence(0.42)
    mix_into(buf, 0.0, tone(660.0, 0.38, frequency_end=1760.0, decay=5.0, vibrato=0.012), 0.72)
    mix_into(buf, 0.04, tone(1320.0, 0.3, frequency_end=2637.0, decay=8.0, harmonics=((1, 1.0), (2, 0.1))), 0.3)
    effects["special.wav"] = buf

    # 彩虹：C 大调琶音一路向上
    buf = silence(0.56)
    for i, f in enumerate((1046.5, 1318.5, 1568.0, 2093.0, 2637.0)):
        mix_into(buf, i * 0.06, tone(f, 0.3, decay=7.0, harmonics=((1, 1.0), (2, 0.35), (4, 0.1))), 0.58)
    mix_into(buf, 0.0, tone(523.25, 0.52, decay=4.0, attack=0.03), 0.16)
    effects["rainbow.wav"] = buf

    # 无效交换：短促低沉的下行“嗡嗡”声
    buf = silence(0.2)
    mix_into(buf, 0.0, tone(190.0, 0.17, frequency_end=120.0, decay=10.0, attack=0.004,
                            harmonics=((1, 1.0), (3, 0.28), (5, 0.1))), 0.8)
    effects["invalid.wav"] = buf

    # 道具：一声轻快的“咔嗒”加下行滑音
    buf = silence(0.26)
    mix_into(buf, 0.0, tone(1200.0, 0.06, decay=30.0, harmonics=((1, 1.0),), attack=0.002), 0.65)
    mix_into(buf, 0.015, tone(520.0, 0.2, frequency_end=260.0, decay=10.0), 0.55)
    effects["tool.wav"] = buf

    # 通关：C 大调小号式号角
    buf = silence(0.86)
    for i, (f, start, length) in enumerate(
        ((523.25, 0.0, 0.14), (659.25, 0.12, 0.14), (783.99, 0.24, 0.14), (1046.5, 0.36, 0.46))
    ):
        mix_into(buf, start, tone(f, length, decay=3.2, harmonics=((1, 1.0), (2, 0.45), (3, 0.2), (4, 0.08))), 0.58)
        mix_into(buf, start, tone(f / 2.0, length, decay=3.0, harmonics=((1, 1.0), (2, 0.2))), 0.2)
    effects["win.wav"] = buf
    return effects


def build_music() -> list[float]:
    """16 秒可循环背景音乐：四个和弦 × 每和弦 4 秒，八分音符分解和弦加柔和铺底。"""
    total = 16.0
    buf = silence(total)
    chords = [
        # (低音铺底根音, 五音, 琶音音阶)
        (130.81, 196.00, (261.63, 329.63, 392.00, 493.88)),  # Cmaj7
        (110.00, 164.81, (220.00, 261.63, 329.63, 392.00)),  # Am7
        (87.31, 130.81, (174.61, 220.00, 261.63, 329.63)),   # Fmaj7
        (98.00, 146.83, (196.00, 246.94, 293.66, 329.63)),   # G6
    ]
    pattern = (0, 1, 2, 3, 2, 1, 2, 3)
    for index, (bass, fifth, notes) in enumerate(chords):
        start = index * 4.0
        # 柔和低音铺底：根音 + 五音，首尾淡入淡出避免循环接缝处爆音
        mix_into(buf, start, tone(bass, 4.0, decay=0.38, attack=0.25, release=1.0,
                                  harmonics=((1, 1.0), (2, 0.3), (3, 0.08))), 0.2)
        mix_into(buf, start, tone(fifth, 4.0, decay=0.42, attack=0.35, release=1.1,
                                  harmonics=((1, 1.0), (2, 0.15))), 0.1)
        # 八分音符分解和弦，高八度增加晶莹感
        for step, note_index in enumerate(pattern):
            at = start + step * 0.5
            f = notes[note_index] * 2.0
            mix_into(buf, at, pluck(f, 0.45, 0.3), 1.0)
            if step % 4 == 0:
                mix_into(buf, at, pluck(f / 2.0, 0.5, 0.18), 1.0)
        # 每小节末尾一个轻巧的装饰音
        mix_into(buf, start + 3.5, pluck(notes[1] * 4.0, 0.4, 0.08), 1.0)

    # 尾部 0.03 秒线性收尾到 0，让整段音乐可以无缝循环
    tail = int(SAMPLE_RATE * 0.03)
    for i in range(tail):
        buf[-1 - i] *= i / tail
    return buf


def main() -> None:
    random.seed(20261229)  # 仅为将来可能的噪声成分固定种子，当前合成完全确定
    for name, samples in build_effects().items():
        write_wav(name, samples, peak=0.82)
    write_wav("bgm.wav", build_music(), peak=0.55)


if __name__ == "__main__":
    main()
