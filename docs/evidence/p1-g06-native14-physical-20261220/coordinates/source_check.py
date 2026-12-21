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
    source = checked(directory/'native-virgl-presenter.c',
                     '97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef')
    checked(directory/'native-presenter-geometry.c',
            'c321a904f7df5f2b483acf6aed464e7f043bbf28efc23b783356446313c29976')
    checked(directory/'native-presenter-geometry.h',
            '170c9de19520762958f5b1ace081dd05a7d4aadd69aa959294be47eaf7ff6df2')
    selected = source[source.index('static int valid_rect('):source.index('static SkrVirtioGpuResult present(')]
    selected += source[source.index('static int option_number('):source.index('int p1_native_presenter_open(')]
    stub = (ROOT/'source_coordinates.c').read_text(encoding='ascii')
    print(stub.replace('/* REVIEWED_FUNCTIONS */', selected))


if __name__ == '__main__':
    main()
