#!/usr/bin/env python3
"""Render Chumrunner's deterministic adaptive score and district ambience."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import hashlib
import json
import math
from pathlib import Path
import shutil
import tempfile
import wave

import numpy as np


SAMPLE_RATE = 44_100
SAMPLE_WIDTH = 2
CHANNELS = 1
GENERATOR = "chumrunner_adaptive_audio_generator"
GENERATOR_VERSION = "1.0"
SEED_SCHEME = "stable-v2"
PHASE_SCALE = 1 << 32
WAVE_SCALE = 32_767
TARGET_PEAK = 11_000


@dataclass(frozen=True)
class AmbienceSpec:
    cue: str
    filename: str
    seed: int
    duration: int
    base_cycles: tuple[int, ...]
    pulse_steps: int
    character: str


@dataclass(frozen=True)
class ScoreSpec:
    cue: str
    filename: str
    seed: int
    duration: int
    steps: int
    root_millihz: int
    scale_millihz: tuple[int, ...]
    bass_pattern: tuple[int, ...]
    lead_pattern: tuple[int, ...]
    pad_ratios: tuple[tuple[int, int], ...]
    pulse_divisor: int
    character: str


AMBIENCE_SPECS = (
    AmbienceSpec(
        "null-market-ambience",
        "ambience/null_market.wav",
        0x4E554C4C,
        12,
        (71, 109, 173, 269, 419, 653),
        24,
        "rain tarps, vendor power and distant public-address tones",
    ),
    AmbienceSpec(
        "azure-transit-ambience",
        "ambience/azure_transit.wav",
        0x415A5552,
        12,
        (47, 97, 193, 389, 773, 1543),
        18,
        "rail harmonics, platform relays and tunnel pressure",
    ),
    AmbienceSpec(
        "kestrel-lab-ambience",
        "ambience/kestrel_lab.wav",
        0x4B455354,
        12,
        (83, 167, 331, 661, 1321, 2647),
        16,
        "sterile ventilation, glass instruments and diagnostic clocks",
    ),
    AmbienceSpec(
        "brine-ward-ambience",
        "ambience/brine_ward.wav",
        0x4252494E,
        12,
        (59, 127, 251, 503, 1009, 2017),
        20,
        "clinic filtration, respirators and low emergency paging",
    ),
    AmbienceSpec(
        "sump-gardens-ambience",
        "ambience/sump_gardens.wav",
        0x53554D50,
        12,
        (37, 79, 157, 313, 631, 1259),
        15,
        "water wheels, grow lamps and improvised irrigation",
    ),
    AmbienceSpec(
        "cinder-steps-ambience",
        "ambience/cinder_steps.wav",
        0x43494E44,
        12,
        (101, 211, 419, 839, 1669, 3343),
        28,
        "foundry fans, chain lifts and hot metal resonance",
    ),
    AmbienceSpec(
        "pale-quarter-ambience",
        "ambience/pale_quarter.wav",
        0x50414C45,
        12,
        (43, 89, 179, 359, 719, 1439),
        12,
        "memorial chimes, sea wind and quiet municipal machinery",
    ),
    AmbienceSpec(
        "glassbank-ambience",
        "ambience/glassbank.wav",
        0x474C4153,
        12,
        (67, 137, 277, 557, 1117, 2237),
        32,
        "tower climate systems, security scans and elevator motors",
    ),
)


def hz_milli(value: float) -> int:
    return int(round(value * 1000.0))


SCORE_SPECS = (
    ScoreSpec(
        "chumrunner-theme",
        "score/chumrunner_theme.wav",
        0x5448454D,
        16,
        24,
        hz_milli(55.00),
        tuple(map(hz_milli, (55.00, 65.41, 73.42, 82.41, 98.00, 110.00))),
        (0, 0, 3, 1),
        (0, 2, 4, 3),
        ((1, 1), (6, 5), (3, 2)),
        3,
        "the title motif: guarded, warm and tidebound",
    ),
    ScoreSpec(
        "missed-call",
        "score/missed_call.wav",
        0x4D495353,
        16,
        24,
        hz_milli(49.00),
        tuple(map(hz_milli, (49.00, 58.27, 65.41, 73.42, 87.31, 98.00))),
        (0, 2, 1, 3),
        (0, 1, 4, 2),
        ((1, 1), (6, 5), (4, 3)),
        4,
        "Act I restraint, unanswered calls and rain on cheap windows",
    ),
    ScoreSpec(
        "low-tide",
        "score/low_tide.wav",
        0x4C4F5754,
        16,
        28,
        hz_milli(55.00),
        tuple(map(hz_milli, (55.00, 61.74, 73.42, 82.41, 92.50, 110.00))),
        (0, 1, 3, 2),
        (3, 1, 4, 2),
        ((1, 1), (9, 8), (3, 2)),
        4,
        "Act II motion, narrowing options and machinery below the waterline",
    ),
    ScoreSpec(
        "borrowed-names",
        "score/borrowed_names.wav",
        0x424F5252,
        16,
        32,
        hz_milli(46.25),
        tuple(map(hz_milli, (46.25, 55.00, 61.74, 69.30, 82.41, 92.50))),
        (0, 3, 1, 4),
        (4, 2, 1, 3),
        ((1, 1), (5, 4), (8, 5)),
        2,
        "Act III fractured identities and a pulse that will not settle",
    ),
    ScoreSpec(
        "tideglass",
        "score/tideglass.wav",
        0x54494445,
        16,
        36,
        hz_milli(41.20),
        tuple(map(hz_milli, (41.20, 49.00, 55.00, 61.74, 73.42, 82.41))),
        (0, 4, 2, 3),
        (5, 3, 1, 4),
        ((1, 1), (6, 5), (5, 3)),
        2,
        "Act IV resolve, exposed systems and the harbor turning",
    ),
    ScoreSpec(
        "red-water",
        "score/red_water.wav",
        0x52454457,
        16,
        36,
        hz_milli(55.00),
        tuple(map(hz_milli, (55.00, 58.27, 73.42, 77.78, 87.31, 103.83))),
        (0, 3, 0, 4),
        (5, 2, 4, 1),
        ((1, 1), (16, 15), (3, 2)),
        1,
        "physical combat, clipped breath and accelerating danger",
    ),
    ScoreSpec(
        "choir-of-locks",
        "score/choir_of_locks.wav",
        0x43484F49,
        16,
        32,
        hz_milli(65.41),
        tuple(map(hz_milli, (65.41, 77.78, 87.31, 98.00, 116.54, 130.81))),
        (0, 4, 1, 5),
        (5, 1, 4, 2),
        ((1, 1), (7, 6), (2, 1)),
        2,
        "Matrix intrusion, crystalline locks and recursive threat",
    ),
    ScoreSpec(
        "names-in-glass",
        "score/names_in_glass.wav",
        0x4E414D45,
        16,
        24,
        hz_milli(61.74),
        tuple(map(hz_milli, (61.74, 73.42, 82.41, 92.50, 110.00, 123.47))),
        (0, 2, 4, 1),
        (0, 4, 3, 5),
        ((1, 1), (6, 5), (3, 2)),
        6,
        "cinematic reflection, remembered voices and fragile human detail",
    ),
    ScoreSpec(
        "breakwater",
        "score/breakwater.wav",
        0x42524541,
        16,
        36,
        hz_milli(49.00),
        tuple(map(hz_milli, (49.00, 58.27, 65.41, 82.41, 87.31, 110.00))),
        (0, 4, 3, 5),
        (5, 4, 2, 3),
        ((1, 1), (6, 5), (9, 5)),
        1,
        "finale pressure, collective resolve and a line held against the sea",
    ),
)


def triangle_from_phase(phase: np.ndarray) -> np.ndarray:
    folded = np.abs(phase.astype(np.int64) - (PHASE_SCALE // 2))
    return WAVE_SCALE - ((folded * (4 * WAVE_SCALE)) // PHASE_SCALE)


def periodic_triangle(
    frames: np.ndarray, total_frames: int, cycles: int, phase: int = 0
) -> np.ndarray:
    increment = int(cycles) * PHASE_SCALE // total_frames
    values = (frames * increment + phase) % PHASE_SCALE
    return triangle_from_phase(values)


def note_triangle(
    frames: np.ndarray, frequency_millihz: int, phase: int = 0
) -> np.ndarray:
    increment = (
        int(frequency_millihz) * PHASE_SCALE //
        (SAMPLE_RATE * 1000)
    )
    values = (frames * increment + phase) % PHASE_SCALE
    return triangle_from_phase(values)


def parabolic_envelope(length: int) -> np.ndarray:
    local = np.arange(length, dtype=np.int64)
    return (
        4 * local * (length - local) * WAVE_SCALE
    ) // max(1, length * length)


def attack_decay_envelope(length: int, attack: int) -> np.ndarray:
    local = np.arange(length, dtype=np.int64)
    attack = max(1, min(attack, length - 1))
    result = np.empty(length, dtype=np.int64)
    rising = local < attack
    result[rising] = (
        local[rising] * WAVE_SCALE // attack
    )
    release_length = max(1, length - attack)
    falling = length - local[~rising]
    result[~rising] = (
        falling * falling * WAVE_SCALE //
        (release_length * release_length)
    )
    return result


def seeded_phase(seed: int, index: int) -> int:
    value = (seed ^ (index * 0x9E3779B9)) & 0xFFFFFFFF
    value = (value * 1_664_525 + 1_013_904_223) & 0xFFFFFFFF
    return value


def render_ambience(spec: AmbienceSpec) -> np.ndarray:
    total = SAMPLE_RATE * spec.duration
    frames = np.arange(total, dtype=np.int64)
    mix = np.zeros(total, dtype=np.int64)
    weights = (9, 7, 6, 5, 4, 3)

    for index, (cycles, weight) in enumerate(
        zip(spec.base_cycles, weights, strict=True)
    ):
        phase = seeded_phase(spec.seed, index)
        mix += periodic_triangle(
            frames, total, cycles, phase
        ) * weight

    shimmer_cycles = spec.base_cycles[-1] * 2 + (spec.seed % 29)
    shimmer = periodic_triangle(
        frames, total, shimmer_cycles, seeded_phase(spec.seed, 7)
    )
    gate_phase = (
        frames * spec.pulse_steps * PHASE_SCALE // total
    ) % PHASE_SCALE
    gate = WAVE_SCALE - np.abs(
        gate_phase - (PHASE_SCALE // 2)
    ) * (2 * WAVE_SCALE) // (PHASE_SCALE // 2)
    gate = np.maximum(gate, 0)
    mix += shimmer * gate * 3 // WAVE_SCALE

    pulse_length = total // spec.pulse_steps
    for step in range(spec.pulse_steps):
        if (step + spec.seed) % 3 != 0:
            continue
        start = step * pulse_length
        end = (
            total if step == spec.pulse_steps - 1
            else (step + 1) * pulse_length
        )
        length = end - start
        local = np.arange(length, dtype=np.int64)
        envelope = attack_decay_envelope(length, max(1, length // 18))
        tone = note_triangle(
            local,
            36_000 + int(spec.seed % 23_000),
            seeded_phase(spec.seed, step + 11),
        )
        mix[start:end] += tone * envelope * 2 // WAVE_SCALE

    return master_pcm(mix, loop=True)


def render_score(spec: ScoreSpec) -> np.ndarray:
    total = SAMPLE_RATE * spec.duration
    frames = np.arange(total, dtype=np.int64)
    mix = np.zeros(total, dtype=np.int64)

    for index, (numerator, denominator) in enumerate(spec.pad_ratios):
        cycle_numerator = (
            spec.root_millihz * numerator * spec.duration
        )
        cycle_denominator = denominator * 1000
        cycles = max(
            1,
            (
                cycle_numerator + cycle_denominator // 2
            ) // cycle_denominator,
        )
        mix += periodic_triangle(
            frames,
            total,
            cycles,
            seeded_phase(spec.seed, index),
        ) * (5 - index)

    step_starts = np.array(
        [
            total * step // spec.steps
            for step in range(spec.steps + 1)
        ],
        dtype=np.int64,
    )
    for step in range(spec.steps):
        start = int(step_starts[step])
        end = int(step_starts[step + 1])
        length = end - start
        local = np.arange(length, dtype=np.int64)
        envelope = parabolic_envelope(length)

        bass_index = spec.bass_pattern[(step // 2) % len(spec.bass_pattern)]
        bass = note_triangle(
            local,
            spec.scale_millihz[bass_index],
            seeded_phase(spec.seed, step + 17),
        )
        mix[start:end] += bass * envelope * 6 // WAVE_SCALE

        lead_index = spec.lead_pattern[step % len(spec.lead_pattern)]
        lead_frequency = spec.scale_millihz[lead_index] * 2
        lead = note_triangle(
            local,
            lead_frequency,
            seeded_phase(spec.seed, step + 53),
        )
        lead_weight = 4 if step % spec.pulse_divisor == 0 else 2
        mix[start:end] += (
            lead * envelope * lead_weight // WAVE_SCALE
        )

        if step % spec.pulse_divisor == 0:
            drum_envelope = attack_decay_envelope(
                length, max(1, length // 30)
            )
            drum = note_triangle(local, 48_000)
            mix[start:end] += (
                drum * drum_envelope * 7 // WAVE_SCALE
            )

        if step % 4 == 2:
            tick_envelope = attack_decay_envelope(
                length, max(1, length // 80)
            )
            tick = note_triangle(
                local, 2_200_000, seeded_phase(spec.seed, step + 97)
            )
            mix[start:end] += (
                tick * tick_envelope * 2 // WAVE_SCALE
            )

    return master_pcm(mix, loop=True)


def master_pcm(mix: np.ndarray, *, loop: bool) -> np.ndarray:
    total = int(np.sum(mix, dtype=np.int64))
    mean = (
        total // mix.size
        if total >= 0
        else -((-total) // mix.size)
    )
    centered = mix.astype(np.int64) - mean
    peak = int(np.max(np.abs(centered)))
    if peak <= 0:
        raise ValueError("rendered audio is silent")
    pcm = (
        centered * TARGET_PEAK // peak
    ).clip(-32_768, 32_767).astype("<i2")
    if loop:
        pcm[-1] = pcm[0]
    return pcm


def audio_metrics(pcm: np.ndarray) -> tuple[float, float]:
    normalized = pcm.astype(np.float64) / 32_768.0
    peak = float(np.max(np.abs(normalized)))
    rms = math.sqrt(float(np.mean(normalized * normalized)))
    return (
        round(20.0 * math.log10(max(peak, 1.0e-12)), 6),
        round(20.0 * math.log10(max(rms, 1.0e-12)), 6),
    )


def seam_metrics(pcm: np.ndarray) -> dict[str, float | bool]:
    normalized = pcm.astype(np.float64) / 32_768.0
    differences = np.diff(normalized)
    typical_step = math.sqrt(float(np.mean(differences * differences)))
    boundary_step = abs(float(normalized[0] - normalized[-1]))
    step_ratio = boundary_step / max(typical_step, 1.0e-12)
    window = min(4096, len(normalized) // 4)
    head = math.sqrt(float(np.mean(normalized[:window] ** 2)))
    tail = math.sqrt(float(np.mean(normalized[-window:] ** 2)))
    level_ratio = head / max(tail, 1.0e-12)
    seamless = step_ratio <= 0.1 and 0.5 <= level_ratio <= 2.0
    if not seamless:
        raise ValueError(
            f"loop seam failed: step={step_ratio:.6f} "
            f"level={level_ratio:.6f}"
        )
    return {
        "step_ratio": round(step_ratio, 6),
        "level_ratio": round(level_ratio, 6),
        "seamless": True,
    }


def write_wave(path: Path, pcm: np.ndarray) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as stream:
        stream.setnchannels(CHANNELS)
        stream.setsampwidth(SAMPLE_WIDTH)
        stream.setframerate(SAMPLE_RATE)
        stream.writeframes(pcm.tobytes())


def artifact_record(
    root: Path,
    *,
    cue: str,
    filename: str,
    seed: int,
    duration: int,
    character: str,
    role: str,
    pcm: np.ndarray,
) -> dict[str, object]:
    path = root / filename
    write_wave(path, pcm)
    peak_dbfs, rms_dbfs = audio_metrics(pcm)
    return {
        "file": filename,
        "cue": cue,
        "seed": seed,
        "variation": 1,
        "options": {
            "role": role,
            "character": character,
            "duration_seconds": duration,
        },
        "loop": True,
        "duration_seconds": float(duration),
        "peak_dbfs": peak_dbfs,
        "rms_dbfs": rms_dbfs,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "sources": [],
        "seam": seam_metrics(pcm),
    }


def render_all(root: Path) -> None:
    if root.exists():
        shutil.rmtree(root)
    root.mkdir(parents=True)
    artifacts: list[dict[str, object]] = []

    for spec in AMBIENCE_SPECS:
        pcm = render_ambience(spec)
        artifacts.append(
            artifact_record(
                root,
                cue=spec.cue,
                filename=spec.filename,
                seed=spec.seed,
                duration=spec.duration,
                character=spec.character,
                role="district-ambience",
                pcm=pcm,
            )
        )
    for spec in SCORE_SPECS:
        pcm = render_score(spec)
        artifacts.append(
            artifact_record(
                root,
                cue=spec.cue,
                filename=spec.filename,
                seed=spec.seed,
                duration=spec.duration,
                character=spec.character,
                role="adaptive-score",
                pcm=pcm,
            )
        )

    manifest = {
        "schema_version": 1,
        "generator": GENERATOR,
        "generator_version": GENERATOR_VERSION,
        "command": "render",
        "format": "mono 44100 Hz signed 16-bit PCM WAV",
        "audio": {
            "sample_rate": SAMPLE_RATE,
            "channels": CHANNELS,
            "sample_width": SAMPLE_WIDTH,
            "encoding": "signed PCM WAV",
        },
        "seed_scheme": SEED_SCHEME,
        "artifacts": artifacts,
    }
    (root / "manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )


def generated_files(root: Path) -> dict[str, bytes]:
    return {
        path.relative_to(root).as_posix(): path.read_bytes()
        for path in sorted(root.rglob("*"))
        if path.is_file()
    }


def check_output(root: Path) -> None:
    if not root.is_dir():
        raise ValueError(f"adaptive audio directory is missing: {root}")
    with tempfile.TemporaryDirectory(
        prefix="chumrunner-adaptive-audio-"
    ) as temporary:
        candidate = Path(temporary) / "adaptive"
        render_all(candidate)
        expected = generated_files(candidate)
        actual = generated_files(root)
    if set(actual) != set(expected):
        missing = sorted(set(expected) - set(actual))
        extra = sorted(set(actual) - set(expected))
        raise ValueError(
            f"adaptive audio file set differs: "
            f"missing={missing} extra={extra}"
        )
    for filename, expected_bytes in expected.items():
        if actual[filename] != expected_bytes:
            raise ValueError(
                f"adaptive audio is not reproducible: {filename}"
            )


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("assets/audio/adaptive"),
        help="output directory (default: assets/audio/adaptive)",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="regenerate in a temporary directory and compare every byte",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    try:
        if args.check:
            check_output(args.output)
            print(
                "adaptive audio reproducibility passed: "
                f"{len(AMBIENCE_SPECS)} ambience loops, "
                f"{len(SCORE_SPECS)} score loops"
            )
        else:
            render_all(args.output)
            print(
                f"rendered {len(AMBIENCE_SPECS)} ambience loops and "
                f"{len(SCORE_SPECS)} score loops to {args.output}"
            )
    except (OSError, ValueError) as error:
        print(f"adaptive audio generation failed: {error}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
