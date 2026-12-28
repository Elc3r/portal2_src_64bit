"""Pinned source and minimal Bink/AVI configuration shared by both builds."""
import hashlib
import os
from pathlib import Path
import tarfile
import tempfile
import urllib.request

version = "6.1.6"
digest = "d4fcb164028dd3beee5d92c0ac72e46aac6973c75ea12dc14de07bf8f407370a"

libraries = ("avformat", "avcodec", "swscale", "swresample", "avutil")
options = [
    "--disable-gpl", "--disable-version3", "--disable-nonfree",
    "--disable-autodetect", "--disable-everything", "--disable-asm",
    "--disable-programs", "--disable-doc", "--disable-network",
    "--disable-avdevice", "--disable-avfilter", "--enable-swresample",
    "--disable-postproc", "--enable-swscale", "--enable-protocol=file",
    "--enable-demuxer=bink,avi", "--enable-decoder=bink,rawvideo,binkaudio_dct,binkaudio_rdft",
]


def download(work, url, sha256):
    work.mkdir(parents=True, exist_ok=True)
    archive = work / url.rsplit("/", 1)[1]
    if not archive.exists() or hashlib.sha256(archive.read_bytes()).hexdigest() != sha256:
        with tempfile.TemporaryDirectory(dir=work) as staging:
            temp = Path(staging) / archive.name
            urllib.request.urlretrieve(url, temp)
            if hashlib.sha256(temp.read_bytes()).hexdigest() != sha256:
                raise SystemExit(f"Incorrect SHA256: {archive}")
            os.replace(temp, archive)
    return archive


def prepare_source(work):
    archive = download(work, f"https://ffmpeg.org/releases/ffmpeg-{version}.tar.xz", digest)
    source = work / f"ffmpeg-{version}"
    if not source.exists():
        with tempfile.TemporaryDirectory(dir=work) as staging:
            with tarfile.open(archive) as tar:
                tar.extractall(staging, filter="data")
            os.replace(Path(staging) / source.name, source)
    return source
