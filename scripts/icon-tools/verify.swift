import AppKit
let root = CommandLine.arguments[1]
let evidence = CommandLine.arguments[2]
let ico = try Data(contentsOf:URL(fileURLWithPath:root + "/assets/app-icon/Animation Studio Original.ico"))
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

func verifyPalette(_ bitmap:NSBitmapImageRep) {
    var dark=0, purple=0, cream=0
    for y in stride(from:0,to:bitmap.pixelsHigh,by:max(1,bitmap.pixelsHigh/256)) { for x in stride(from:0,to:bitmap.pixelsWide,by:max(1,bitmap.pixelsWide/256)) {
        let c=bitmap.colorAt(x:x,y:y)!
        func near(_ r:CGFloat,_ g:CGFloat,_ b:CGFloat)->Bool {
            abs(c.redComponent-r/255)<0.06 && abs(c.greenComponent-g/255)<0.06 && abs(c.blueComponent-b/255)<0.06 && c.alphaComponent>0.99
        }
        if near(41,41,52) {dark += 1}
        if near(115,88,214) {purple += 1}
        if near(245,240,230) {cream += 1}
    }}
    precondition(dark>100 && purple>100 && cream>100)
    print("Original palette verified: dark=\(dark), purple=\(purple), cream=\(cream)")
}
verifyPalette(bitmap)
if CommandLine.arguments.count>3 {
    let pid=pid_t(CommandLine.arguments[3])!
    let running=NSRunningApplication(processIdentifier:pid)!
    precondition(running.bundleURL?.path==app)
    let icon=running.icon!
    icon.size=NSSize(width:256,height:256)
    let rep=NSBitmapImageRep(data:icon.tiffRepresentation!)!
    verifyPalette(rep)
    try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:evidence + "/running-process-icon.png"))
    print("Running process icon verified: PID \(pid), bundle \(running.bundleURL!.path)")
}
