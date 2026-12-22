"""Check the white-on-black title and two lines of dialogue in Test-Chinese."""
from pathlib import Path
from struct import unpack_from
import sys


def check(filename, box, bounds):
    # The port captures uncompressed, top-down 32-bit BMP. Read one channel
    # inside these two solid black panels, avoiding scene details and borders.
    data = Path(filename).read_bytes()
    offset, = unpack_from('<I', data, 10)
    assert unpack_from('<iiHH', data, 18) == (2560, -1440, 1, 32)
    x0, y0, x1, y1 = box
    ink = mid = 0
    rows = []
    for y in range(y0, y1):
        pos = offset + 4 * (2560 * y + x0)
        line = data[pos:pos + 4 * (x1 - x0):4]
        count = sum(v >= 128 for v in line)
        ink += count
        mid += sum(32 <= v <= 223 for v in line)
        if count > 8:
            columns = [x0 + i for i, v in enumerate(line) if v >= 128]
            rows.append((y, columns[0], columns[-1]))

    # Keep antialiasing, but catch a return to the original enlarged masks.
    # Original midtone/ink ratios were 0.54–0.56 (title) and ~0.8 (dialogue).
    assert ink > 8000 and 0.03 < mid / ink < 0.35, (filename, ink, mid)
    bands = []
    for y, left, right in rows:
        if not bands or y > bands[-1][3] + 2:
            bands.append([left, y, right, y])
        else:
            old = bands[-1]
            bands[-1] = [min(left, old[0]), old[1], max(right, old[2]), y]
    assert len(bands) == len(bounds), (filename, bands)
    for actual, expected in zip(bands, bounds):
        # Regional forms differ in ink coverage. Allow several pixels for
        # contours and AA. Dialogue length also varies with the translation.
        assert all(ref is None or abs(value - ref) <= 6
                   for value, ref in zip(actual, expected)), (filename, actual)
    print(f'{filename}  text bounds {bands}  midtone/ink {mid / ink:.3f}')


if __name__ == '__main__':
    check(sys.argv[1], (84, 0, 408, 166), [(130, 16, 360, 122)])
    check(sys.argv[2], (555, 1140, 2260, 1305), [(582, 1160, None, 1215), (582, 1231, None, 1286)])
