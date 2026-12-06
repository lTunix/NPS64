# Library sound

`insert-cartridge.mp3` is the original effect supplied for the cartridge insertion
animation. Keep the original here. `scripts/compile_ui_audio.py` decodes it to
48 kHz stereo signed 16-bit PCM while building the package, trims encoder silence
and applies a short boundary fade. Only `insert-cartridge.pcm` is packaged.
The console does not decode MP3 or read an audio file during the animation.

The effect starts once when insertion finishes (1.25 seconds into the existing
animation), and stops on cancellation or ROM startup. It uses the existing
AudioOut worker independently of the N64 audio FIFO and its prefill/resampler.
