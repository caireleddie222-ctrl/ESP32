from PIL import Image, ImageDraw, ImageFont

W, H = 1600, 1050
img = Image.new("RGB", (W, H), "#f7f9fc")
d = ImageDraw.Draw(img)

def font(size, bold=False):
    name = "segoeuib.ttf" if bold else "segoeui.ttf"
    return ImageFont.truetype(f"C:/Windows/Fonts/{name}", size)

F_TITLE = font(34, True)
F_SUB = font(17)
F_BOX = font(21, True)
F_NORMAL = font(16)
F_SMALL = font(13)
F_PIN = font(14, True)

def text(x, y, s, f=F_NORMAL, fill="#18263a", anchor=None):
    d.text((x, y), s, font=f, fill=fill, anchor=anchor)

def line(points, fill, width=5):
    d.line(points, fill=fill, width=width, joint="curve")

text(55, 35, "ESP32-XXSR69 / Classic ESP32 4-Motor RC Car Wiring", F_TITLE)
text(55, 78, "Based on the GPIO constants in src/main.cpp - confirm the physical board/module pinout before wiring", F_SUB, "#526170")

# ESP32 board
d.rounded_rectangle((55, 145, 445, 755), radius=18, fill="#243a5e", outline="#15223a", width=5)
d.rounded_rectangle((105, 120, 395, 168), radius=12, fill="#dfe7f3", outline="#9aa9bf", width=3)
text(250, 144, "ESP32-XXSR69 / WROOM", F_NORMAL, "#18263a", "mm")
d.rounded_rectangle((135, 180, 365, 410), radius=12, fill="#b6c4dc")
text(250, 285, "ESP32", font(26, True), "white", "mm")
text(250, 325, "classic ESP32 DevKit", F_NORMAL, "#dbeafe", "mm")

for y in range(205, 711, 40):
    d.ellipse((68, y-7, 82, y+7), fill="#e5edf8")
    d.ellipse((418, y-7, 432, y+7), fill="#e5edf8")

text(92, 194, "VIN / 5V", F_PIN, "white")
text(92, 234, "GND", F_PIN, "white")
text(92, 274, "3V3", F_PIN, "white")

right_labels = {
    205: "GPIO23",
    245: "GPIO32",
    285: "GPIO33",
    325: "GPIO25",
    365: "GPIO26",
    405: "GPIO27",
    445: "GPIO17 TRIG",
    485: "GPIO18 ECHO",
}
for y, s in right_labels.items():
    text(410, y-8, s, F_PIN, "white", "ra")

d.rounded_rectangle((90, 785, 410, 880), radius=10, fill="white", outline="#9aa9bf")
text(250, 805, "Firmware pins", F_NORMAL, "#18263a", "mm")
text(250, 835, "Motor: 25 ENA, 26 IN1, 27 IN2", F_SMALL, anchor="mm")
text(250, 860, "Motor: 32 ENB, 33 IN3, 23 IN4", F_SMALL, anchor="mm")
text(250, 878, "Ultrasonic: 17 TRIG, 18 ECHO", F_SMALL, anchor="mm")

# L298N
d.rounded_rectangle((600, 190, 990, 710), radius=18, fill="#bb4a45", outline="#77302d", width=5)
text(795, 225, "L298N Dual H-Bridge", F_BOX, "white", "mm")
d.rounded_rectangle((640, 260, 950, 355), radius=8, fill="#d9dde5", outline="#636b78")
text(795, 292, "HEATSINK / MODULE", font(19, True), anchor="mm")
text(795, 323, "OUT1/OUT2 = left motors", F_NORMAL, anchor="mm")
text(795, 348, "OUT3/OUT4 = right motors", F_NORMAL, anchor="mm")

l298_inputs = {385: "ENA", 425: "IN1", 465: "IN2", 505: "IN3", 545: "IN4", 585: "ENB"}
for y, s in l298_inputs.items():
    d.ellipse((592, y-8, 608, y+8), fill="#e9edf3")
    text(625, y-8, s, F_PIN, "white")
for y, s in {385: "+12V", 425: "GND", 465: "5V OUT"}.items():
    d.ellipse((982, y-8, 998, y+8), fill="#e9edf3")
    text(968, y-8, s, F_PIN, "white", "ra")
text(795, 625, "Set 5V enable jumper according to module design", F_SMALL, "white", "mm")
text(795, 653, "Logic GND and power GND must be common", F_SMALL, "white", "mm")

# Motors
def motor_box(x, y, title, left=False):
    d.rounded_rectangle((x, y, x+410, y+180), radius=14, fill="white", outline="#9aa9bf", width=3)
    text(x+205, y+28, title, F_BOX, anchor="mm")
    d.rounded_rectangle((x+40, y+85, x+175, y+143), radius=8, fill="#facc15", outline="#9a7200", width=4)
    d.rounded_rectangle((x+230, y+85, x+365, y+143), radius=8, fill="#facc15", outline="#9a7200", width=4)
    text(x+107, y+114, "LEFT FRONT" if left else "RIGHT FRONT", F_SMALL, anchor="mm")
    text(x+297, y+114, "LEFT REAR" if left else "RIGHT REAR", F_SMALL, anchor="mm")

motor_box(1120, 190, "Left motors (channel A)", True)
text(1325, 342, "OUT1 / OUT2 - parallel pair", F_SMALL, anchor="mm")
motor_box(1120, 410, "Right motors (channel B)", False)
text(1325, 562, "OUT3 / OUT4 - parallel pair", F_SMALL, anchor="mm")

# Ultrasonic
d.rounded_rectangle((1120, 665, 1530, 855), radius=14, fill="#087ea4", outline="#075985", width=5)
text(1325, 695, "HC-SR04 Ultrasonic", font(20, True), "white", "mm")
for cx in (1245, 1405):
    d.ellipse((cx-49, 711, cx+49, 809), fill="#dde8ef", outline="#1f2937", width=4)
    d.ellipse((cx-28, 732, cx+28, 788), fill="#26384d")
text(1325, 835, "VCC - TRIG - ECHO - GND", F_NORMAL, "white", "mm")

# Wires and labels
blue, green, purple, red, black, orange = "#1677d2", "#16a34a", "#8b5cf6", "#dc2626", "#1f2937", "#f97316"
line([(425,205),(535,205),(535,385),(600,385)], blue)
text(500, 188, "ENA GPIO25", F_SMALL, blue)
line([(425,245),(555,245),(555,425),(600,425)], purple)
text(500, 228, "IN1 GPIO26", F_SMALL, purple)
line([(425,285),(565,285),(565,465),(600,465)], purple)
text(500, 268, "IN2 GPIO27", F_SMALL, purple)
line([(425,325),(575,325),(575,505),(600,505)], purple)
text(500, 308, "IN3 GPIO33", F_SMALL, purple)
line([(425,365),(585,365),(585,545),(600,545)], purple)
text(500, 348, "IN4 GPIO23", F_SMALL, purple)
line([(425,405),(595,405),(595,585),(600,585)], blue)
text(480, 388, "ENB GPIO32", F_SMALL, blue)

# common ground
line([(75,245),(45,245),(45,425),(990,425)], black)

# Power
d.rounded_rectangle((55, 895, 355, 970), radius=12, fill="white", outline="#9aa9bf", width=3)
text(205, 910, "Motor battery", F_BOX, anchor="mm")
text(205, 940, "Match motor voltage/current", F_SMALL, anchor="mm")
text(205, 962, "Battery + -> +12V  |  Battery - -> GND", F_SMALL, anchor="mm")
line([(355,925),(990,925),(990,385)], red)
line([(355,958),(990,958),(990,425)], black)

# 5V rail to sensor
line([(990,465),(1050,465),(1050,760),(1120,760)], red)
text(1060, 445, "5V rail", F_SMALL, red)

# Sensor trigger and echo
line([(1120,790),(1060,790),(1060,445),(425,445)], orange)
text(760, 428, "TRIG GPIO17", F_SMALL, orange)
line([(1120,817),(1045,817),(1045,485),(425,485)], purple)
text(760, 468, "ECHO GPIO18 -> divider -> ESP32", F_SMALL, purple)
d.rounded_rectangle((870,470,1020,546), radius=8, fill="white", outline="#8b5cf6", width=3)
text(945, 485, "ECHO divider", F_NORMAL, "#18263a", "mm")
text(945, 510, "1k + 2k resistors", F_SMALL, anchor="mm")
text(945, 532, "5V -> ESP32 3.3V", F_SMALL, anchor="mm")

# legend/footer
d.rounded_rectangle((55,985,1545,1015), radius=8, fill="white", outline="#d1d5db")
text(70, 992, "Signal blue/purple | Motor supply red | Ground black | Trigger orange | ECHO purple through divider", F_SMALL)
text(1530,992,"Do not power motors from ESP32 5V/3.3V pins",F_SMALL,"#dc2626","ra")

img.save("esp32_xxsr69_wiring.png")
