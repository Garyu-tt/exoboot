import unittest
from pathlib import Path
import audit_stock as audit


def member(name, data=b''):
    fields = [0]*13
    fields[6] = len(data)
    fields[11] = len(name)+1
    header = b'070701'+b''.join(b'%08X' % n for n in fields)
    pre = header + name + b'\0'
    return pre + b'\0'*(-len(pre) % 4) + data + b'\0'*(-len(data) % 4)


class Archive(unittest.TestCase):
    def test_exact_lengths(self):
        body = member(b'init', b'here')
        tail = member(b'TRAILER!!!')
        packet = body+tail+b'\0'*8
        index, end = audit.archive(packet)
        _, start, size = index['init']
        self.assertEqual(packet[start:start+size], b'here')
        self.assertEqual(end, len(body)+len(tail))

    def test_damaged_streams(self):
        body = member(b'init', b'here')
        tail = member(b'TRAILER!!!')
        for bad in [body, body[:-1], body+body+tail, b'BAD'+body[3:]+tail,
                    body[:114]+b'x'+body[115:]+tail, body+member(b'TRAILER!!!', b'bad')]:
            with self.assertRaises(ValueError):
                audit.archive(bad)

    def test_nonstock_image_refused_before_tools(self):
        with self.assertRaises(ValueError):
            audit.Image(Path(__file__))
        with self.assertRaises(ValueError):
            audit.unpack(b'070701', {})


if __name__ == '__main__':
    unittest.main()
