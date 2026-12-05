import AppKit

// Exact 128-point geometry from the left Original symbol in Motion Study.svg.
// Keep the historical output names: deployed bundle/build paths do not change.
let output = CommandLine.arguments[1]
try FileManager.default.createDirectory(atPath: output, withIntermediateDirectories: true)
func color(_ hex: UInt32) -> NSColor {
    NSColor(srgbRed:CGFloat((hex >> 16) & 255)/255,
            green:CGFloat((hex >> 8) & 255)/255, blue:CGFloat(hex & 255)/255, alpha:1)
}
for size in [16,24,32,48,64,128,256,512,1024] {
    let rep = NSBitmapImageRep(bitmapDataPlanes:nil, pixelsWide:size, pixelsHigh:size,
        bitsPerSample:8, samplesPerPixel:4, hasAlpha:true, isPlanar:false,
        colorSpaceName:.deviceRGB, bytesPerRow:size*4, bitsPerPixel:32)!
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep:rep)
    let transform = NSAffineTransform()
    transform.translateX(by:0, yBy:CGFloat(size))
    transform.scaleX(by:CGFloat(size)/128, yBy:-CGFloat(size)/128)
    transform.concat()
    let tile = NSBezierPath(roundedRect:NSRect(x:2,y:2,width:124,height:124), xRadius:29,yRadius:29)
    color(0xf5f0e6).setFill(); tile.fill()
    color(0xd5cfc4).setStroke(); tile.lineWidth=1; tile.stroke()
    let dark = NSBezierPath()
    dark.move(to:NSPoint(x:24,y:93)); dark.line(to:NSPoint(x:24,y:66))
    dark.curve(to:NSPoint(x:69,y:19),controlPoint1:NSPoint(x:24,y:38),controlPoint2:NSPoint(x:42,y:19))
    dark.line(to:NSPoint(x:90,y:19)); dark.line(to:NSPoint(x:90,y:41)); dark.line(to:NSPoint(x:70,y:41))
    dark.curve(to:NSPoint(x:46,y:67),controlPoint1:NSPoint(x:55,y:41),controlPoint2:NSPoint(x:46,y:51))
    dark.line(to:NSPoint(x:46,y:93)); dark.close()
    color(0x292934).setFill(); dark.fill()
    let purple = NSBezierPath()
    purple.move(to:NSPoint(x:50,y:105)); purple.line(to:NSPoint(x:50,y:79))
    purple.curve(to:NSPoint(x:90,y:39),controlPoint1:NSPoint(x:50,y:56),controlPoint2:NSPoint(x:66,y:39))
    purple.line(to:NSPoint(x:105,y:39)); purple.line(to:NSPoint(x:105,y:61)); purple.line(to:NSPoint(x:91,y:61))
    purple.curve(to:NSPoint(x:72,y:81),controlPoint1:NSPoint(x:79,y:61),controlPoint2:NSPoint(x:72,y:69))
    purple.line(to:NSPoint(x:72,y:105)); purple.close()
    color(0x7358d6).setFill(); purple.fill()
    NSGraphicsContext.restoreGraphicsState()
    try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:"\(output)/keyflow-\(size).png"))
}
