# Game Java - M7L team logo -> ps3/team_logo.h (from ps3/art/team_logo.png)
import os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ps3"))
d = open("art/team_logo.png", "rb").read()
open("team_logo.h", "w").write("/* M7L team logo, PNG */\nstatic const unsigned char team_logo[] = {" + ",".join(map(str, d)) + "};\n")
print("ok: ps3/team_logo.h")
