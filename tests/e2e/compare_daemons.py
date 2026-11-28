#!/usr/bin/env python3
"""Differential end-to-end test: original vs reconstructed MarketReaderDaemon.

Both daemons must be running against the SAME test database copy (MarketDB_RE):
  original : 127.0.0.1:21400  (tests/orig_run)
  ours     : 127.0.0.1:21440  (tests/our_run)
Only test ports and the test DB are used; the production installation is untouched.
"""
import socket
import struct
import sys
import time

ORIG = 21400
OURS = 21440
TID = 0x1122334455667788


def pkt(body):
    return struct.pack('<H', len(body) + 2) + body


def exchange(port, packets, settle=0.6):
    s = socket.create_connection(('127.0.0.1', port), 3)
    s.settimeout(2)
    replies = []
    for body in packets:
        s.sendall(pkt(body))
        time.sleep(settle)
        data = b''
        while True:
            try:
                chunk = s.recv(65535)
            except (socket.timeout, ConnectionResetError, ConnectionAbortedError, OSError):
                break
            if not chunk:
                break
            data += chunk
            if len(data) >= 2:
                n = struct.unpack_from('<H', data)[0]
                if n >= 2 and len(data) >= n:
                    break
        replies.append(data)
    s.close()
    return replies


def hello(v1=11, v2=10, wid=777, extra=True):
    fields = [1, v1, v2, wid] + ([0] if extra else [])
    return struct.pack('<' + 'H' * len(fields), *fields)


def search(search_type=1, order=1, price_type=1, sale_type=2, data_id=7777,
           price=0, unit_price=0, index_id=0, pcid=5555, wid=100):
    return struct.pack('<HQHQBBBBIqqq', 4, TID, wid, pcid, search_type, order,
                       price_type, sale_type, data_id, price, unit_price, index_id)


def lowest(item=7777, wid=100):
    return struct.pack('<HQHI', 7, TID, wid, item)


def parse_reply(data):
    """Split a reply into (cmd, fields); fragment header payload length is skipped."""
    if len(data) < 4:
        return (0, [])
    n, cmd = struct.unpack_from('<HH', data)
    end = n
    fields = []
    fmts = {2: '', 3: 'h', 5: None, 6: 'qhE', 8: 'qhiq', 9: 'qhiE'}
    fmt = fmts.get(cmd)
    if cmd == 5:
        # Fragment header: [u16 len][u16 cmd][u32 total] -> fields start at byte 8.
        off = 8
    else:
        off = 2
    if fmt is not None:
        for c in fmt:
            size = {'h': 2, 'E': 2, 'i': 4, 'q': 8}[c]
            if off + size > end:
                break
            fields.append(struct.unpack_from('<' + {'h': 'H', 'E': 'H', 'i': 'I', 'q': 'Q'}[c],
                                             data, off)[0])
            off += size
    elif cmd == 5:
        for c in 'qhQiqqqQiqqq':
            size = {'q': 8, 'h': 2, 'Q': 1, 'i': 4}[c]
            fields.append(struct.unpack_from('<' + {'q': 'Q', 'h': 'H', 'Q': 'B', 'i': 'I'}[c],
                                             data, off)[0])
            off += size
        count = struct.unpack_from('<H', data, off)[0]
        off += 2
        fields.append(count)
        for _ in range(count):
            elem = []
            for c in 'qQhsqqqqQqiQiis':
                if c == 's':
                    nchars = struct.unpack_from('<H', data, off)[0]
                    elem.append(data[off + 2:off + 2 + 2 * nchars].decode('utf-16-le'))
                    off += 2 + 2 * nchars
                else:
                    size = {'q': 8, 'Q': 1, 'h': 2, 'i': 4}[c]
                    elem.append(struct.unpack_from('<' + {'q': 'Q', 'h': 'H', 'Q': 'B', 'i': 'I'}[c],
                                                   data, off)[0])
                    off += size
            fields.append(elem)
    return (cmd, fields)


def comparable(reply):
    cmd, fields = parse_reply(reply)
    if cmd == 5:
        # The 4th integer of each result element is the seconds remaining until
        # expiration: it legitimately decreases between the two runs.
        for elem in fields:
            if isinstance(elem, list) and len(elem) > 10:
                elem[10] = 'DYNAMIC'
    return (cmd, fields)


SCENARIOS = [
    ('hello-ok', [hello()], None),
    ('hello-bad-mr-version', [hello(v1=10)], None),
    ('hello-bad-common-version', [hello(v2=11)], None),
    ('hello-short-packet', [hello(extra=False)], None),
    ('search-first-page', [hello(), search()], None),
    ('search-unit-price', [hello(), search(price_type=2)], None),
    ('search-reverse', [hello(), search(search_type=3, price=12345, unit_price=1000,
                                        index_id=10019)], None),
    ('search-next-page', [hello(), search(search_type=2, price=12345, unit_price=1000,
                                          index_id=10018)], None),
    ('search-invalid-type', [hello(), search(search_type=0)], None),
    ('search-invalid-key', [hello(), search(search_type=2, price=0)], None),
    ('search-descending', [hello(), search(order=2)], None),
    ('search-prev-multi', [hello(), search(search_type=3, price=30000, unit_price=3000,
                                            index_id=10022)], None),
    ('search-next-multi', [hello(), search(search_type=2, price=12345, unit_price=1000,
                                           index_id=10019)], None),
    ('search-unit-desc', [hello(), search(price_type=2, order=2)], None),
    ('lowest-price', [hello(), lowest()], None),
    ('lowest-invalid-id', [hello(), lowest(item=0)], None),
    ('unauthorized-request', [search()], None),
]


def run():
    failures = 0
    for name, packets, _ in SCENARIOS:
        a = exchange(ORIG, packets)
        b = exchange(OURS, packets)
        ca = [comparable(x) for x in a]
        cb = [comparable(x) for x in b]
        ok = ca == cb
        print('%-24s %s' % (name, 'PASS' if ok else 'FAIL'))
        if not ok:
            failures += 1
            print('   original:', ca)
            print('   ours    :', cb)
    print('%d/%d PASS' % (len(SCENARIOS) - failures, len(SCENARIOS)))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(run())
