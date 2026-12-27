"""Exercise the two command lines without importing the device transport."""
import runpy
import sys
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

TOOLS = Path(__file__).resolve().parents[2] / 'tools'


class SoundMode(unittest.TestCase):
    def run_script(self, name, args, call):
        rpc = Mock(call=call)
        with patch.dict(sys.modules, rpc=rpc), patch.object(sys, 'argv', [name, *args]), \
                patch.object(sys, 'path', [str(TOOLS), *sys.path]), patch('time.sleep'), patch('builtins.print'):
            runpy.run_path(str(TOOLS / name), run_name='__main__')

    def test_demo_is_muted_and_stays_so(self):
        calls = []
        def call(method, text=''):
            calls.append((method, text))
            if method == 7:
                return {'demo': False}
            if method == 1:
                return dict.fromkeys('free_internal free_psram sound_gaps decoded decode_us decode_worst_us pages near_ready'.split(), 0)
            if method == 6:
                return 'ok'
        self.run_script('phases.py', ['1'], call)
        self.assertEqual(calls[:3], [(6, 'set sound 0'), (7, ''), (6, 'long')])
        self.assertNotIn((6, 'set sound 1'), calls)
        calls.clear()
        self.run_script('phases.py', ['--sound', '1'], call)
        self.assertNotIn((6, 'set sound 0'), calls)

    def test_never_loud_after_an_interrupt_or_error(self):
        for mode in ('hero', 'moves', 'glass', 'demo'):
            calls = []
            def call(method, text=''):
                calls.append((method, text))
                if method == 7:
                    raise KeyboardInterrupt
                return 'ok'
            with self.assertRaises(KeyboardInterrupt):
                self.run_script('device_check.py', ['.', mode, '1'], call)
            self.assertEqual(calls, [(6, 'set sound 0'), (7, '')])

    def test_no_test_without_the_mute(self):
        for answer in (['not ready'], RuntimeError('no reply')):
            call = Mock(side_effect=answer)
            with self.assertRaises(RuntimeError):
                self.run_script('phases.py', ['1'], call)
            self.assertEqual([c.args for c in call.call_args_list], [(6, 'set sound 0')])


if __name__ == '__main__':
    unittest.main()
