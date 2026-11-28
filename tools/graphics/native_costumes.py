"""Prepare the native costume screen using the owner's game files and PC tools."""

import argparse
import sys
from pathlib import Path
from xml.sax.saxutils import quoteattr

from native_graphics_apt import transform


# These IDs are consumed by the patched costume movie. Generating their labels
# here avoids loading the PC port's keyboard configuration and SDK.
COSTUME_TEXT = (
    ("SR_CAPE_SHOWN", "CAPE: SHOWN"),
    ("SR_CAPE_HIDDEN", "CAPE: HIDDEN"),
    *((f"SR_COSTUME_CUSTOM_DESC_{slot - 3}", f"Custom suit: textures/Suits/Slot{slot}")
      for slot in range(4, 7)),
)


def add_costume_text(original, entries=COSTUME_TEXT):
    text = original.decode('utf-8-sig')
    end = text.index('</uilocalizedtextlist>')
    entities = {'"': '&quot;'}
    costume_strings = ''.join(
        f'\t<uitext id="{name}" value={quoteattr(value, entities)}/>\r\n'
        for name, value in entries if name.startswith(('SR_CAPE_', 'SR_COSTUME_'))
    )
    return (text[:end] + costume_strings + text[end:]).encode('utf-8-sig')


def set_costume_pictures(pc, entries, suits_dir):
    if suits_dir is None:
        return entries
    from PIL import Image

    result = []
    for name, data, flags in entries:
        kind, slot = name.rsplit('_', 1)
        filename = 'thumb.png' if kind == 'COSTUMETHUMB' else 'fullsize.png'
        path = suits_dir / f'Slot{slot}' / filename
        if path.is_file():
            inner = pc.apt_edit.Archive(data)
            texture_entry = next(entry for entry in inner.entries if not entry['flags'])
            texture = inner.data(texture_entry)
            width, height = pc.xtex.size_of(texture)[:2]
            with Image.open(path) as image:
                resized = image.convert('RGBA').resize((width, height), Image.Resampling.LANCZOS)
                pixels = list(resized.getdata())
            rows = [pixels[start:start + width] for start in range(0, len(pixels), width)]
            texture = pc.xtex.encode(rows, texture)
            data = inner.build(replace={texture_entry['hash']: texture})
        result.append((name, data, flags))
    return result


def build(data_dir, pc_tools, suits_dir=None):
    sys.path.insert(0, str(pc_tools.resolve()))
    import build_ui_mod as pc

    # Keep the recomp's Graphics Options screen and use the PC port's edits
    # for the existing Fortress costume screen and its custom-slot cards.
    ui = pc.apt_edit.Archive(transform((data_dir / 'ui.AST').read_bytes()))
    inner, data, constants = pc.movie_of(ui, 'SCRCOSTUMES')
    edited = pc.edit_costumes(data[1], constants[1])
    archive = ui.build(
        replace={'SCRCOSTUMES': pc.repack(inner, data, constants, *edited)},
        add=set_costume_pictures(pc, pc.costume_picture_entries(ui), suits_dir),
    )

    text = pc.apt_edit.Archive((data_dir / 'text.AST').read_bytes())
    interface_text = text.data(text.find('INTERFACETEXT'))
    localization = text.build(replace={'INTERFACETEXT': add_costume_text(interface_text)})
    for name, contents in [('ui_costumes.AST', archive), ('text_costumes.AST', localization)]:
        path = data_dir / name
        pending = path.with_suffix('.pending')
        pending.write_bytes(contents)
        pending.replace(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, default=Path('game/DATA'))
    parser.add_argument('--pc-tools', type=Path, required=True, help='Superman-Returns-PC/tools/ui')
    parser.add_argument('--suits-dir', type=Path, help='Optional textures/Suits directory with preview PNGs')
    args = parser.parse_args()
    build(args.data, args.pc_tools, args.suits_dir)


if __name__ == '__main__':
    main()
