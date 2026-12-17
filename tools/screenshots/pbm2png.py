#!/usr/bin/env python3
"""PBM (P1) -> PNG для скриншотов IR-GONE.

Полярность: PBM '1' = нарисовано; PIL читает PBM '1' как чёрный (0),
поэтому «нарисовано» = (L < 128).

Одиночные экраны:  name.pbm         -> name.png
Двухпроходные:     name.base.pbm    (весь экран КРОМЕ текста выделения)
                   name.text.pbm    (только текст выделенной строки)
                   -> name.png: нарисованное — белое, текст выделения —
                      чёрный (поверх белой полосы), фон — чёрный.

Использование: python3 pbm2png.py <имена_без_расширения>
"""
import sys
import os
import numpy as np
from PIL import Image


def load_drawn(path):
    """Битовая маска «нарисовано» (PBM '1')."""
    arr = np.array(Image.open(path).convert('L'))
    return arr < 128


def crop135(a):
    return a[:135, :]


def single(name):
    drawn = load_drawn(name + '.pbm')
    out = np.where(drawn, 255, 0).astype(np.uint8)
    img = Image.fromarray(crop135(out), 'L')
    img.save(name + '.png')
    print(name + '.png', img.size)


def double(name):
    base = load_drawn(name + '.base.pbm')
    text = load_drawn(name + '.text.pbm')
    out = np.where(base, 255, 0).astype(np.uint8)
    out[text] = 0                     # текст выделения — чёрный
    img = Image.fromarray(crop135(out), 'L')
    img.save(name + '.png')
    print(name + '.png', img.size)


for name in sys.argv[1:]:
    if os.path.exists(name + '.base.pbm'):
        double(name)
    else:
        single(name)