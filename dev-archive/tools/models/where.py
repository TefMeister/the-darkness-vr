"""Where the game's packs are and where unpacked files go. Unpacked files are the game's: never into a repository."""
import os
import tempfile

CONTENT = os.environ.get("DK_CONTENT", "D:/the-darkness-build/game-files/Content")
PACKS = os.path.join(CONTENT, "Xdf")
TEXTURES = os.path.join(CONTENT, "Textures")
OUT = os.environ.get("DK_MODELS_OUT", os.path.join(tempfile.gettempdir(), "dk_models"))


def out(name=""):
    """A path in the output folder; stops if that folder lies inside a git repository."""
    at = os.path.abspath(OUT)
    while True:
        if os.path.exists(os.path.join(at, ".git")):
            raise SystemExit("DK_MODELS_OUT is inside a repository: the game's files do not go there")
        up = os.path.dirname(at)
        if up == at:
            break
        at = up
    os.makedirs(OUT, exist_ok=True)
    return os.path.join(OUT, name)
