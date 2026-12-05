#!/usr/bin/env python3
"""Experimental offline decoder for the panel1 low-gain CU8 recording.

Requires NumPy. Defaults describe the observed capture, not a general RF decoder.
Field meanings remain provisional. CRC parameters match all distinct frames
recovered from the button 1 through button 3 recordings.
"""

import argparse
from collections import Counter
import json
from pathlib import Path

import numpy as np


def calculate_crc16(message_bytes):
    """MSB-first CRC: polynomial 0x8005, initial 0xffff, no final XOR."""
    checksum = 0xFFFF
    for message_byte in message_bytes:
        checksum ^= message_byte << 8
        for bit_index in range(8):
            checksum = ((checksum << 1) ^ (0x8005 if checksum & 0x8000 else 0)) & 0xFFFF
    return checksum


def decode_capture(capture_path, sample_rate, power_threshold=60):
    raw_samples = np.fromfile(capture_path, dtype=np.uint8)
    if not len(raw_samples) or len(raw_samples) % 2:
        raise ValueError("Expected a nonempty CU8 file with complete I/Q pairs")
    sample_pairs = raw_samples.reshape(-1, 2)
    clipped_fraction = np.mean(np.any((sample_pairs == 0) | (sample_pairs == 255), axis=1))
    centered_samples = sample_pairs.astype(float) - 127.5
    signal = centered_samples[:, 0] + 1j * centered_samples[:, 1]
    window_samples = max(1, round(sample_rate * 20e-6))
    smoothed_power = np.convolve(
        np.abs(signal) ** 2, np.ones(window_samples) / window_samples, mode="same"
    )
    # Power is in squared CU8 counts, not calibrated RF power or dBm.
    active = smoothed_power > power_threshold
    edges = np.r_[0, np.flatnonzero(active[1:] != active[:-1]) + 1, len(active)]
    packets = []
    margin_samples = max(1, round(sample_rate * 40e-6))
    phase_span = max(1, round(sample_rate * 5e-6))
    for start_sample, end_sample in zip(edges[:-1], edges[1:]):
        if not active[start_sample] or end_sample - start_sample < sample_rate * 0.0045:
            continue
        # The power threshold can cut into the first/last symbol. Keep real
        # samples on both sides and locate the preamble rather than padding bits.
        segment = signal[
            max(0, start_sample - margin_samples) : min(len(signal), end_sample + margin_samples)
        ]
        phase = np.unwrap(np.angle(segment))
        frequency = (phase[phase_span:] - phase[:-phase_span]) * sample_rate / (
            2 * np.pi * phase_span
        )
        # Higher-frequency tone is provisionally represented by a 1.
        states = frequency > -65000
        transitions = np.flatnonzero(states[1:] != states[:-1]) + 1
        # Exclude noise outside the carrier from symbol-clock fitting.
        transitions = transitions[
            (transitions > 2 * margin_samples)
            & (transitions < len(states) - 2 * margin_samples)
        ]
        if len(transitions) < 20:
            continue
        best_clock = None
        for symbol_us in np.arange(24.9, 25.31, 0.005):
            symbol_samples = symbol_us * sample_rate / 1e6
            circular_mean = np.exp(2j * np.pi * transitions / symbol_samples).mean()
            candidate = (
                float(abs(circular_mean)),
                float(symbol_samples),
                float(np.angle(circular_mean) * symbol_samples / (2 * np.pi)),
            )
            if best_clock is None or candidate[0] > best_clock[0]:
                best_clock = candidate
        clock_fit, symbol_samples, clock_offset = best_clock
        centers = np.arange(clock_offset + symbol_samples / 2, len(states), symbol_samples)
        bit_string = "".join(
            "1" if states[round(center)] else "0"
            for center in centers
            if 0 <= round(center) < len(states)
        )
        sampled_bit_count = len(bit_string)
        expected_prefix = "aa" * 12 + "2dd4"
        prefix_bits = "10" * 48 + "0010110111010100"
        prefix_position = bit_string.find(prefix_bits)
        if prefix_position >= 0 and len(bit_string) >= prefix_position + 200:
            bit_string = bit_string[prefix_position : prefix_position + 200]
        # Keep malformed candidates visible instead of silently padding their bits.
        frame_hex = None
        if len(bit_string) % 8 == 0:
            frame_hex = bytes(
                int(bit_string[index : index + 8], 2)
                for index in range(0, len(bit_string), 8)
            ).hex()
        after_sync_hex = (
            frame_hex[len(expected_prefix):]
            if frame_hex and frame_hex.startswith(expected_prefix) else None
        )
        checksum_valid = None
        if after_sync_hex and len(after_sync_hex) == 22:
            message_bytes = bytes.fromhex(after_sync_hex)
            checksum_valid = calculate_crc16(message_bytes[:-2]) == int.from_bytes(
                message_bytes[-2:], "big"
            )
        packets.append({
            "start_seconds": round(float(start_sample / sample_rate), 6),
            "duration_us": round(float((end_sample - start_sample) / sample_rate * 1e6), 2),
            "symbol_us": round(symbol_samples / sample_rate * 1e6, 3),
            "clock_fit": round(clock_fit, 4),
            "bit_count": len(bit_string),
            "sampled_bit_count": sampled_bit_count,
            "frame_hex": frame_hex,
            "expected_prefix": bool(frame_hex and frame_hex.startswith(expected_prefix)),
            "after_sync_hex": after_sync_hex,
            "checksum_valid": checksum_valid,
        })
    groups = []
    for packet in packets:
        if not groups or packet["start_seconds"] - groups[-1][-1]["start_seconds"] > 0.1:
            groups.append([])
        groups[-1].append(packet)
    return {
        "capture": str(capture_path),
        "sample_rate": sample_rate,
        "power_threshold": power_threshold,
        "duration_seconds": len(signal) / sample_rate,
        "clipped_pair_fraction": float(clipped_fraction),
        "method": "Two-tone frequency slicing with fitted ~25.1 us symbol clock; MSB-first CRC16 poly=0x8005 init=0xffff xorout=0, big-endian checksum",
        "checksum_counts": {
            "valid": sum(packet["checksum_valid"] is True for packet in packets),
            "invalid": sum(packet["checksum_valid"] is False for packet in packets),
            "not_checked": sum(packet["checksum_valid"] is None for packet in packets),
        },
        "frame_counts": dict(Counter(packet["frame_hex"] or "unaligned" for packet in packets)),
        "groups": [
            {
                "start_seconds": group[0]["start_seconds"],
                "last_frame_seconds": group[-1]["start_seconds"],
                "frame_count": len(group),
                "after_sync_counts": dict(Counter(packet["after_sync_hex"] or "unrecognized" for packet in group)),
            }
            for group in groups
        ],
        "packets": packets,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--sample-rate", type=int, default=1000000)
    parser.add_argument(
        "--power-threshold", type=float, default=60,
        help="Smoothed envelope threshold in squared CU8 counts (default: 60)",
    )
    parser.add_argument("--output", type=Path, required=True)
    arguments = parser.parse_args()
    if arguments.sample_rate <= 0:
        parser.error("sample rate must be positive")
    if not np.isfinite(arguments.power_threshold) or arguments.power_threshold <= 0:
        parser.error("power threshold must be finite and positive")
    report = decode_capture(arguments.capture, arguments.sample_rate, arguments.power_threshold)
    arguments.output.write_text(json.dumps(report, indent=2) + "\n")
    print(f"Duration: {report['duration_seconds']:.3f} seconds")
    print(f"Clipped sample pairs: {report['clipped_pair_fraction']:.6%}")
    print(f"Frames: {len(report['packets'])}; groups: {len(report['groups'])}")
    print(f"CRC checks: {report['checksum_counts']}")
    for frame_hex, count in report["frame_counts"].items():
        print(f"{count:3d} x {frame_hex}")
    print(f"Report: {arguments.output}")


if __name__ == "__main__":
    main()
