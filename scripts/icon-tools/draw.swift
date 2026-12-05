import AppKit

// Original “Keyflow” mark. Coordinates are a 1024-point design grid.
let output = CommandLine.arguments[1]
try FileManager.default.createDirectory(atPath: output, withIntermediateDirectories: true)
func color(_ r: CGFloat, _ g: CGFloat, _ b: CGFloat) -> NSColor {
    NSColor(srgbRed:r/255, green:g/255, blue:b/255, alpha:1)
}
for size in [16,24,32,48,64,128,256,512,1024] {
    let rep = NSBitmapImageRep(bitmapDataPlanes:nil, pixelsWide:size, pixelsHigh:size,
        bitsPerSample:8, samplesPerPixel:4, hasAlpha:true, isPlanar:false,
        colorSpaceName:.deviceRGB, bytesPerRow:size*4, bitsPerPixel:32)!
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep:rep)
    let transform = NSAffineTransform(); transform.scale(by:CGFloat(size)/1024); transform.concat()
    let tile = NSBezierPath(roundedRect:NSRect(x:72,y:72,width:880,height:880), xRadius:204,yRadius:204)
    NSGradient(starting:color(31,45,77), ending:color(10,18,37))!.draw(in:tile, angle:-70)
    // Two offset animation trajectories form an open, rising gesture.
    let curve = NSBezierPath()
    curve.move(to:NSPoint(x:224,y:312))
    curve.curve(to:NSPoint(x:800,y:718), controlPoint1:NSPoint(x:548,y:282), controlPoint2:NSPoint(x:470,y:754))
    curve.lineWidth = size <= 24 ? 83 : 68; curve.lineCapStyle = .round
    color(76,224,204).setStroke(); curve.stroke()
    if size >= 32 {
        let echo = NSBezierPath(); echo.move(to:NSPoint(x:238,y:222))
        echo.curve(to:NSPoint(x:790,y:604),controlPoint1:NSPoint(x:552,y:208),controlPoint2:NSPoint(x:534,y:610))
        echo.lineWidth=19; echo.lineCapStyle = .round
        color(76,224,204).withAlphaComponent(0.30).setStroke(); echo.stroke()
    }
    // Warm keyframe, deliberately oversized for 16px recognition.
    let key = NSBezierPath()
    key.move(to:NSPoint(x:527,y:728)); key.line(to:NSPoint(x:689,y:566))
    key.line(to:NSPoint(x:527,y:404)); key.line(to:NSPoint(x:365,y:566)); key.close()
    color(14,25,46).setStroke(); key.lineWidth=38; key.lineJoinStyle = .round; key.stroke()
    NSGradient(starting:color(255,219,151),ending:color(255,158,90))!.draw(in:key,angle:-90)
    NSGraphicsContext.restoreGraphicsState()
    try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:"\(output)/keyflow-\(size).png"))
}
