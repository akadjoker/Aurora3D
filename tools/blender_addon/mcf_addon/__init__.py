# ##### BEGIN GPL LICENSE BLOCK #####
#  MCF Mesh Chunk Format — Blender addon package.
#
#  Importer: File > Import > MCF (.mcf)  -> .mcf (+ .mcs + .mca)
#  Exporter: File > Export > MCF (.mcf)  -> .mcf (+ .mcs + .mca)
#
#  Modules:
#    mcf_format.py   shared MCF reader/writer
#    import_mcf.py   importer (mesh + skeleton + animations)
#    export_mcf.py   exporter (mesh + skeleton + animations)
# ##### END GPL LICENSE BLOCK #####

bl_info = {
    "name": "MCF Mesh Chunk Format",
    "author": "djoker",
    "version": (0, 3, 0),
    "blender": (4, 0, 0),
    "location": "File > Import/Export > MCF (.mcf)",
    "description": "Import/export Mesh Chunk Format (.mcf/.mcs/.mca)",
    "category": "Import-Export",
}

if "bpy" in locals():
    import importlib
    if "mcf_format" in locals():
        importlib.reload(mcf_format)
    if "import_mcf" in locals():
        importlib.reload(import_mcf)
    if "export_mcf" in locals():
        importlib.reload(export_mcf)

from . import mcf_format   # noqa: E402
from . import import_mcf   # noqa: E402
from . import export_mcf   # noqa: E402


def register():
    import_mcf.register()
    export_mcf.register()


def unregister():
    export_mcf.unregister()
    import_mcf.unregister()


if __name__ == "__main__":
    register()
