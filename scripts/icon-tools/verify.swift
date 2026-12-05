import AppKit
let root = CommandLine.arguments[1]
let evidence = CommandLine.arguments[2]
let ico = try Data(contentsOf:URL(fileURLWithPath:root + "/assets/app-icon/Animation Studio Custom.ico"))
func u16(_ at:Int)->Int { Int(ico[at]) | Int(ico[at+1]) << 8 }
func u32(_ at:Int)->Int { u16(at) | u16(at+2) << 16 }
precondition(u16(0)==0 && u16(2)==1 && u16(4)==7)
for (index,size) in [16,24,32,48,64,128,256].enumerated() {
    let entry=6+index*16, length=u32(6+index*16+8), offset=u32(6+index*16+12)
    precondition(u16(entry+6)==32 && offset+length<=ico.count)
    let decoded=NSBitmapImageRep(data:ico.subdata(in:offset..<offset+length))!
    precondition(decoded.pixelsWide==size && decoded.pixelsHigh==size && decoded.hasAlpha && decoded.samplesPerPixel==4)
    var transparent=0, opaque=0
    for y in 0..<size { for x in 0..<size {
        let a=decoded.colorAt(x:x,y:y)!.alphaComponent
        if a==0 {transparent += 1}; if a==1 {opaque += 1}
    }}
    precondition(transparent>0 && opaque>0)
    print("ICO \(size)x\(size): decoded RGBA32, transparent=\(transparent), opaque=\(opaque)")
}
let app=root + "/release/Animation Studio Native.app"
let workspace=NSWorkspace.shared.icon(forFile:app)
workspace.size=NSSize(width:256,height:256)
let bitmap=NSBitmapImageRep(data:workspace.tiffRepresentation!)!
let png=bitmap.representation(using:.png,properties:[:])!
try png.write(to:URL(fileURLWithPath:evidence + "/after.png"))
let before=NSBitmapImageRep(data:try Data(contentsOf:URL(fileURLWithPath:evidence + "/before.png")))!
var changed=0
for y in 0..<min(256,bitmap.pixelsHigh) { for x in 0..<min(256,bitmap.pixelsWide) {
    if bitmap.colorAt(x:x*bitmap.pixelsWide/256,y:y*bitmap.pixelsHigh/256) != before.colorAt(x:x*before.pixelsWide/256,y:y*before.pixelsHigh/256) { changed += 1 }
}}
precondition(changed>1000, "NSWorkspace still displays the old icon")
print("NSWorkspace display changed pixels: \(changed) / 65536")
let center=bitmap.colorAt(x:bitmap.pixelsWide/2,y:bitmap.pixelsHigh/2)!.usingColorSpace(.sRGB)!
precondition(center.redComponent>0.85 && center.greenComponent>0.45 && center.blueComponent<0.75)
print("NSWorkspace center matches warm Keyflow diamond")
