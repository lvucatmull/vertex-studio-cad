"""Register compound-suffix shots without claiming ordinary JSON or MOV files."""
import plistlib
import sys

with open(sys.argv[1], "rb") as stream:
    info = plistlib.load(stream)
shot_type = "studio.animation.shot"
info["CFBundleDocumentTypes"] = [{
    "CFBundleTypeName": "Animation Studio Shot",
    "CFBundleTypeRole": "Editor",
    "LSHandlerRank": "Owner",
    "LSItemContentTypes": [shot_type],
    "CFBundleTypeExtensions": ["animation.json"],
}]
info["UTExportedTypeDeclarations"] = [{
    "UTTypeIdentifier": shot_type,
    "UTTypeDescription": "Animation Studio Shot",
    "UTTypeConformsTo": ["public.json"],
    "UTTypeTagSpecification": {"public.filename-extension": ["animation.json"]},
}]
with open(sys.argv[1], "wb") as stream:
    plistlib.dump(info, stream)
