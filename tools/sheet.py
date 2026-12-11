"""Contact sheet: tools/sheet.py OUT.png IN1.png IN2.png ... (2 columns, each image at half size)."""
import sys
from PIL import Image
ims = [Image.open(p).convert('RGB') for p in sys.argv[2:]]
w, h = ims[0].size[0] // 2, ims[0].size[1] // 2
cols = 2
rows = (len(ims) + cols - 1) // cols
out = Image.new('RGB', (w * cols, h * rows))
for i, im in enumerate(ims):
    out.paste(im.resize((w, h), Image.LANCZOS), ((i % cols) * w, (i // cols) * h))
out.save(sys.argv[1])
