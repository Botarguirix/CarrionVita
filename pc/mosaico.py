"""Une las capturas del arnes en una imagen. Uso: mosaico.py <carpeta> <salida.png>"""
import glob, sys
from PIL import Image
fs = sorted(glob.glob(sys.argv[1] + "/captura_*.bmp")); m = Image.new("RGB", (1280, 180 * max(1, (len(fs) + 3) // 4)))
for i, f in enumerate(fs): m.paste(Image.open(f).convert("RGB").resize((320, 180)), (i % 4 * 320, i // 4 * 180))
m.save(sys.argv[2])
