"""Only the enabled setting is applied. Recognise the old bank for receipt-based removal."""
import json
from pathlib import Path

KEY = 'pspSpriteFilter'
SIDECAR = 'psp-sprites-v32.bin'
MAGIC = b'TORPSP32'
CATALOG = json.loads(Path(__file__).with_name('psp_sprite_bodies.json').read_text(encoding='utf-8'))
