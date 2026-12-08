import pathlib

from PIL import Image, ImageDraw, ImageFont

from generate_textures import PANELS, brushed

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "Installer" / "Art"
ICONS = ROOT / "Assets" / "Icon"
INK = (28, 30, 34)
AMBER = (255, 179, 71)
LOGO_GRID = 128
LOGO_DISC = (20, 22, 26)
BAR_WIDTH = 16
BAR_BOTTOM = 106
DOT_RADIUS = 6
DOT_GAP = 11
BARS = [(24, 66, (255, 179, 71)), (44, 42, (184, 242, 107)), (68, 24, (91, 200, 255)), (88, 52, (197, 139, 255))]
OVERSAMPLING = 4
ICON_SIZE = 512
ICO_SIZES = [16, 24, 32, 48, 64, 128, 256]
BUTTONS = {"back": "Back", "next": "Next", "install": "Install", "finish": "Finish", "cancel": "Cancel"}


def surface(name, width, height):
    tile = brushed(*PANELS[name])
    image = Image.new("RGB", (width, height))
    for left in range(0, width, tile.width):
        for top in range(0, height, tile.height):
            image.paste(tile, (left, top))
    return image


def bevel(image):
    draw = ImageDraw.Draw(image)
    right, bottom = image.width - 1, image.height - 1
    draw.line([(0, bottom), (0, 0), (right, 0)], fill=(242, 244, 247), width=3)
    draw.line([(0, bottom), (right, bottom), (right, 0)], fill=(58, 62, 69), width=3)


def logo(size):
    large = size * OVERSAMPLING
    scale = large / LOGO_GRID
    image = Image.new("RGBA", (large, large), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.ellipse([scale, scale, large - scale, large - scale], fill=LOGO_DISC)
    for left, top, colour in BARS:
        draw.rectangle([left * scale, top * scale, (left + BAR_WIDTH) * scale, BAR_BOTTOM * scale], fill=colour)
        x, y = (left + BAR_WIDTH / 2) * scale, (top - DOT_GAP) * scale
        radius = DOT_RADIUS * scale
        draw.ellipse([x - radius, y - radius, x + radius, y + radius], fill=colour)
    return image.resize((size, size), Image.LANCZOS)


def place_logo(image, left, top, size):
    mark = logo(size)
    image.paste(mark, (left, top), mark)


def font(size):
    for name in ("segoeuib.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            continue
    return ImageFont.load_default(size)


def side():
    image = surface("metal_dark.png", 430, 824)
    place_logo(image, 45, 150, 340)
    draw = ImageDraw.Draw(image)
    draw.text((215, 560), "ArpeTechDrums", font=font(48), fill=AMBER, anchor="mm")
    draw.text((215, 616), "VST Pro", font=font(36), fill=AMBER, anchor="mm")
    draw.text((215, 676), "MetaGLSL", font=font(28), fill=(217, 221, 226), anchor="mm")
    bevel(image)
    return image


def small():
    image = surface("metal_dark.png", 232, 232)
    place_logo(image, 16, 16, 200)
    bevel(image)
    return image


def button(label):
    image = surface("metal_header.png", 240, 69)
    bevel(image)
    ImageDraw.Draw(image).text((120, 34), label, font=font(28), fill=INK, anchor="mm")
    return image


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    ICONS.mkdir(parents=True, exist_ok=True)
    surface("metal_panel.png", 1272, 922).save(OUTPUT / "back.png")
    side().save(OUTPUT / "side.png")
    small().save(OUTPUT / "small.png")
    for name, label in BUTTONS.items():
        button(label).save(OUTPUT / f"button_{name}.bmp")
    logo(ICON_SIZE).save(ICONS / "icon.png")
    logo(ICO_SIZES[-1]).save(OUTPUT / "app.ico", sizes=[(size, size) for size in ICO_SIZES])


if __name__ == "__main__":
    main()
