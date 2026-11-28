import unittest
import xml.etree.ElementTree as ET

from native_costumes import add_costume_text


class CostumeTextTest(unittest.TestCase):
    def test_adds_only_costume_strings_and_preserves_original_text(self):
        original = b'\xef\xbb\xbf<uilocalizedtextlist><uitext id="old" value="Original"/>\r\n</uilocalizedtextlist>'
        localized = add_costume_text(original, [('unrelated', 'Skip'), ('SR_CAPE_SHOWN', 'Cape & "on"')])
        entries = {entry.attrib['id']: entry.attrib['value'] for entry in ET.fromstring(localized)}
        self.assertEqual(entries, {'old': 'Original', 'SR_CAPE_SHOWN': 'Cape & "on"'})
        self.assertEqual(localized.count(b'\xef\xbb\xbf'), 1)

    def test_default_localization_contains_both_cape_states_and_three_slots(self):
        localized = add_costume_text(b'<uilocalizedtextlist></uilocalizedtextlist>')
        entries = {entry.attrib['id']: entry.attrib['value'] for entry in ET.fromstring(localized)}
        self.assertEqual(entries['SR_CAPE_SHOWN'], 'CAPE: SHOWN')
        self.assertEqual(entries['SR_CAPE_HIDDEN'], 'CAPE: HIDDEN')
        for slot in range(4, 7):
            self.assertIn(f'Slot{slot}', entries[f'SR_COSTUME_CUSTOM_DESC_{slot - 3}'])
