import numpy as np
from scipy.io import wavfile
from scipy.signal import firwin, fftconvolve

fs, d = wavfile.read("capture.wav")
iq = d[:, 0].astype(float) + 1j * d[:, 1].astype(float)
offset = 4e6  # Zigbee channel freq minus SDR center freq

iq *= np.exp(-2j*np.pi*offset/fs*np.arange(len(iq)))
iq = fftconvolve(iq, firwin(201, 1.5e6, fs=fs), mode="same")

n = int(fs * 100e-6)  # 100 µs blocks
p = np.mean(np.abs(iq[:len(iq)//n*n].reshape(-1, n))**2, axis=1)

noise = np.median(p[p < np.percentile(p, 30)])
burst = p[p > noise * 10]  # 10 dB threshold, check by plotting p
snr = 10*np.log10(burst/noise - 1)
print(np.percentile(snr, [10, 50, 90]))