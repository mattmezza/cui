#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reproduce the original variable face and collection with FontTools 4.63.0."""
from io import BytesIO
from pathlib import Path

from fontTools.designspaceLib import (
    AxisDescriptor, DesignSpaceDocument, InstanceDescriptor, SourceDescriptor,
)
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTCollection, TTFont
from fontTools.varLib import build


def font(width, stem, family="CUI Test Variable"):
    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder([".notdef", "space", "W", "i"])
    builder.setupCharacterMap({32: "space", 87: "W", 105: "i"})
    metrics = {".notdef": (500, 0), "space": (240, 0), "W": (width, 50), "i": (260, 50)}
    glyphs = {}
    for name in metrics:
        pen = TTGlyphPen(None)
        if name in {"W", "i"}:
            # Distinct advances and matching contours across masters.
            right = width - 50 if name == "W" else 50 + stem
            pen.moveTo((50, 0))
            pen.lineTo((right, 0))
            pen.lineTo((right, 600 if name == "W" else 450))
            pen.lineTo((50, 600 if name == "W" else 450))
            pen.closePath()
        glyphs[name] = pen.glyph()
    builder.setupGlyf(glyphs)
    builder.setupHorizontalMetrics(metrics)
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupNameTable({"familyName": family, "styleName": "Regular"})
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
    builder.setupPost()
    builder.setupMaxp()
    builder.font["head"].created = builder.font["head"].modified = 3400000000
    builder.font.recalcTimestamp = False
    data = BytesIO()
    builder.save(data)
    return TTFont(data, recalcTimestamp=False)


document = DesignSpaceDocument()
document.addAxis(AxisDescriptor(tag="wght", name="Weight", minimum=400, default=400, maximum=900))
document.addAxis(AxisDescriptor(tag="wdth", name="Width", minimum=60, default=100, maximum=140))
for name, weight, percent, width, stem in [
    ("Regular", 400, 100, 650, 50),
    ("Heavy", 900, 100, 650, 180),
    ("Narrow", 400, 60, 390, 50),
    ("Wide", 400, 140, 910, 50),
]:
    document.addSource(
        SourceDescriptor(name=name, location={"Weight": weight, "Width": percent},
                         font=font(width, stem))
    )
variable, _, _ = build(document)
variable.recalcTimestamp = False
variable.save(Path(__file__).with_name("CuiTestVariable.ttf"))

document.addInstance(InstanceDescriptor(
    name="Compact", familyName="CUI Test Variable", styleName="Compact",
    location={"Weight": 400, "Width": 60},
))
named, _, _ = build(document)
named.recalcTimestamp = False
collection = TTCollection()
collection.fonts = [font(910, 45, "CUI Test Collection Static"), named]
collection.save(Path(__file__).with_name("CuiTestCollection.ttc"))
