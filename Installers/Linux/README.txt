NeuralNote is an audio-to-MIDI plugin that uses MuScriptor, a Kyutai/Mirelo neural network, for transcription.

To install the Standalone app and VST3 for your user (in ~/.local/bin and ~/.vst3, with a menu entry), run this from this folder:

  ./install.sh

Options:
  --app        only the app
  --vst3       only the VST3
  --system     for every user, in /usr/local (run with sudo)
  --uninstall  removes them again, with the same options

install.sh checks that the libraries NeuralNote needs are installed. The GPU is used through Vulkan, which needs the Vulkan loader (libvulkan.so.1) and your GPU's Vulkan driver; without them, NeuralNote transcribes on the CPU.

Everything in NeuralNote runs locally on your computer. No audio data is sent to any server, and NeuralNote does not collect any data from you.

For more information about NeuralNote, visit:
- https://neuralnote.co

To check out the source code, report issues, request features, contribute, visit:
- https://github.com/DamRsn/NeuralNote

For more information about MuScriptor, visit:
- https://kyutai.org/blog/2026-07-10-muscriptor/
