"""Emit an isolated CPU-only harness using the reviewed C functions verbatim."""
from hashlib import sha256
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent


def checked(path, expected):
    data = path.read_bytes()
    if path.is_symlink() or sha256(data).hexdigest() != expected:
        raise ValueError('review source change before using the coordinate harness')
    return data.decode('ascii')


def main():
    directory = Path(sys.argv[1]) / 'tools' / 'p1'
    skr = Path(sys.argv[2])
    checked(skr/'tools/virgl/virtio_gpu_virgl.h',
            '54899105e9e46aee1e23d565ced0c72931e9d201eeef88b341bb8d9a02300605')
    checked(skr/'include/skrillex/virtio_gpu.h',
            'edbb85b637e44be22f679886f86e8225bc9275884718c0df02367f22fa6fd1f3')
    source = checked(directory/'native-virgl-presenter.c',
                     '97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef')
    checked(directory/'native-presenter-geometry.c',
            'c321a904f7df5f2b483acf6aed464e7f043bbf28efc23b783356446313c29976')
    checked(directory/'native-presenter-geometry.h',
            '170c9de19520762958f5b1ace081dd05a7d4aadd69aa959294be47eaf7ff6df2')
    selected = source[source.index('static int valid_rect('):source.index('static SkrVirtioGpuResult present(')]
    selected += source[source.index('static int option_number('):source.index('int p1_native_presenter_open(')]
    stub = checked(ROOT/'source_coordinates.c',
                   'bf050d138ca2a1b27a334b9d84bb415499b602cc5edab37df4d2278371bf6901')
    print(stub.replace('/* REVIEWED_FUNCTIONS */', selected))


if __name__ == '__main__':
    main()
