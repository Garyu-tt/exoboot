#!/usr/bin/env python3
"""Synthetic KiB identities only. No inputs, hardware access or launch decision."""
import unittest

M = 1024
PHYSICAL = 4096*M
PERSISTENT = (1280+8+128+8+16+16)*M
TRANSFER = 32*M
EXTRA_GPU = 256*M+2128


def capacity(total, cma, free, cma_free, swap=(0,0,0)):
    # The complement of MemTotal is outside this illustrative Linux ledger.
    if (any(type(x) is not int or x%4 for x in (total,cma,free,cma_free)) or
        not (0 < total <= PHYSICAL and 0 <= cma_free <= cma <= total and
             0 <= free-cma_free <= total-cma) or swap != (0,0,0)):
        raise ValueError('inconsistent or swap-enabled model')
    return dict(outside=PHYSICAL-total, reserved_pool_used=cma-cma_free,
                reserved_pool_free=cma_free, ordinary_used=total-cma-free+cma_free,
                ordinary_free=free-cma_free)


def policy(*, writable=False, prestage=False, gpu_extra=0):
    return (PERSISTENT + (128*M if writable else 0) + (TRANSFER if prestage else 0)
            + max(280*M, (24+256)*M + gpu_extra))


class Budget(unittest.TestCase):
    def test_partition_and_aliases(self):
        before = capacity(3712*M,512*M,2128*M,128*M)
        self.assertEqual(sum(before.values()),PHYSICAL)
        self.assertEqual(before['ordinary_used'],1200*M)
        # One synthetic 64 MiB DMA allocation exported twice. Distinct resource
        # identities are supplied by construction, never inferred from RSS.
        references = [('pool0','renderer',64*M),('pool0','presenter',64*M)]
        unique = {key:n for key,_,n in references}
        self.assertEqual(sum(unique.values()),64*M)
        self.assertEqual(sum(n for _,_,n in references),128*M)
        self.assertLessEqual(sum(unique.values()),before['reserved_pool_used'])
        self.assertEqual(before['ordinary_free'],2000*M)

    def test_transition(self):
        # The synthetic transfer becomes resident. Charging its bytes again
        # after staging would lose the same 32 MiB twice.
        a = capacity(3712*M,512*M,2128*M,128*M)
        b = capacity(3712*M,512*M,2096*M,128*M)
        x = a['ordinary_free'] - policy(writable=True,prestage=True)
        y = b['ordinary_free'] - policy(writable=True)
        self.assertEqual((x,y),(104*M,104*M))
        self.assertEqual(b['ordinary_free']-policy(writable=True,gpu_extra=EXTRA_GPU),-157776)

    def test_floors(self):
        self.assertEqual(policy(),1777664)
        self.assertEqual(policy(writable=True),1908736)
        self.assertEqual(policy(writable=True,prestage=True),1941504)
        self.assertEqual(policy(writable=True,gpu_extra=EXTRA_GPU),2173008)
        f = capacity(3712*M,512*M,1992*M-4,128*M)
        self.assertEqual(f['ordinary_free']-policy(writable=True),-4)

    def test_failures(self):
        for args in [(3712*M,512*M,2128*M,128*M,(1,0,0)),
                     (3712*M,512*M,2128*M,128*M,(0,0,4)),
                     (3712*M,512*M,3700*M,0),(3712*M,512*M,128*M,256*M),
                     (3712*M,512*M,2128*M+1,128*M)]:
            with self.assertRaises(ValueError):
                capacity(*args)


if __name__ == '__main__':
    unittest.main()
