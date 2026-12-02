"""waveod Studio: the PC app for the waveod firmware."""
from importlib import metadata as _metadata

try:
    __version__ = _metadata.version('waveod-studio')
except _metadata.PackageNotFoundError:     # a packed app without its metadata, or the sources on the path
    __version__ = 'dev'
