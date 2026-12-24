#!/usr/bin/env python3
"""lic.py PNG : 0 when the .NET 3.5 setup's licence page is on the screen"""
from PIL import Image
import sys
im=Image.open(sys.argv[1]).convert('RGB'); w=(255,255,255); g=(192,199,200)
sys.exit(0 if im.getpixel((300,40))==w and im.getpixel((90,180))==w and im.getpixel((100,300))==g and im.getpixel((100,440))==g else 1)
