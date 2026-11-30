import asyncio
import struct
import time
import unittest
from types import SimpleNamespace

from t1000_ble import APP_LIMIT, APP_LOAD_ADDR, DfuError, FastDfu, SEEED_OTA_B, fast_flash


class Bootloader:
    mtu_size = 247

    def __init__(self, reply_to_flush=True):
        self.data = bytearray()
        self.reply_to_flush = reply_to_flush
        self.first_data_at = None
        self.paused = False

    async def start_notify(self, _uuid, callback):
        self.notify = callback

    async def write_gatt_char(self, uuid, data, response=False):
        if uuid == SEEED_OTA_B:
            if self.first_data_at is None:
                self.first_data_at = time.monotonic()
                self.paused = True
                self.notify(None, bytes([FastDfu.PAUSE]))
                def resume():
                    self.paused = False
                    self.notify(None, bytes([FastDfu.RESUME]))
                asyncio.get_running_loop().call_later(.03, resume)
            self.data.extend(data)
            return
        op = data[4]
        if op == FastDfu.FLUSH and self.first_data_at is not None:
            assert not self.paused
            assert time.monotonic() - self.first_data_at >= len(self.data) / 8192 - .01
        if op == FastDfu.FLUSH and not self.reply_to_flush:
            return
        reply = bytes([op, 3]) if op in (FastDfu.VERSION, FastDfu.ERASE) else bytes([op])
        if op == FastDfu.VERIFY:
            reply += struct.pack('<I', sum(self.data) & 0xffffffff)
        if op != FastDfu.WRITE_BOOT:
            self.notify(None, reply)


class FastDfuTests(unittest.IsolatedAsyncioTestCase):
    async def test_transfer_drains_before_flush(self):
        client = Bootloader()
        image = bytes(range(256)) * 4
        tail = bytearray(48)
        struct.pack_into('<I', tail, 12, APP_LOAD_ADDR)
        await fast_flash(client, SimpleNamespace(limit=APP_LIMIT, dry_run=False), image, tail)
        self.assertEqual(client.data, image)

    async def test_flush_timeout_identifies_command(self):
        client = Bootloader(reply_to_flush=False)
        dfu = FastDfu(client)
        await dfu.start()
        with self.assertRaisesRegex(DfuError, 'FLUSH: .*sent=0 bytes'):
            await dfu.cmd(dfu.FLUSH, timeout=.01)


if __name__ == '__main__':
    unittest.main()
