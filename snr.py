import argparse
import matplotlib.pyplot as plt
import numpy as np


def main() -> None:
    parser = argparse.ArgumentParser(description="Inspect a 100 ms window from a .f32 log.")
    parser.add_argument("file", nargs="?", default="/home/niko/results/test_id_11_snr.f32", help="Path to .f32 file")
    parser.add_argument("--fs", type=float, default=4e6, help="SDR sample rate in Hz")
    parser.add_argument("--decim", type=int, default=1000, help="Keep One in N factor")
    parser.add_argument("--start", type=float, default=35, help="Window start time in seconds")
    args = parser.parse_args()

    window_sec = 0.2# 100 ms window
    data = np.fromfile(args.file, dtype=np.float32)
    data = data[np.isfinite(data)]
    if data.size == 0:
        raise SystemExit("No valid float32 samples found.")

    eff_fs = args.fs / max(1, args.decim)
    total_sec = data.size / eff_fs
    t_start = max(0.0, min(args.start, max(0.0, total_sec - window_sec)))
    t_end = min(total_sec, t_start + window_sec)

    i0 = int(t_start * eff_fs)
    i1 = int(t_end * eff_fs)
    win_data = data[i0:i1]
    win_time_ms = (np.arange(win_data.size, dtype=np.float64) / eff_fs + t_start) * 1000.0

    print(f"Total capture: {total_sec:.2f} s | Showing {t_start:.3f} s to {t_end:.3f} s (100 ms window)")

    fig, ax = plt.subplots(figsize=(10, 4.5))
    ax.plot(win_time_ms, win_data, linewidth=1.0)
    ax.set_title(f"100 ms Window ({t_start:.3f} s – {t_end:.3f} s)")
    ax.set_xlabel("Time (ms)")
    ax.set_ylabel("Power / SNR (dB)")
    ax.set_xlim(t_start * 1000.0, t_end * 1000.0)
    ax.grid(True, alpha=0.3)
    fig.tight_layout()
    plt.show()


if __name__ == "__main__":
    main()