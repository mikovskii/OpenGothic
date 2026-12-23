import Foundation
import SceneKit
import Metal
typealias V = SIMD3<Float>
enum Failure: Error { case invalidArchive, corruptMesh, noMetal, missingWorld }
let base = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support/Steam/steamapps/common/TheChroniclesOfMyrtana/Data")
let archive = try Data(contentsOf: base.appendingPathComponent("KM_Worlds.mod"), options: .mappedIfSafe)
func read(_ i:Int, _ n:Int=4) throws -> Int {
    guard i>=0, i+n<=archive.count else { throw Failure.invalidArchive }
    var result=0
    for j in 0..<n {result |= Int(archive[i+j]) << (8*j)}
    return result
}
struct Mesh {
    var points=[V](), indices=[UInt32]()
    var low=V(repeating:Float.infinity), high=V(repeating:-Float.infinity)
    init(_ start:Int, _ size:Int) throws {
        let end=start+size
        guard end<=archive.count, size>128,
              let header=archive.range(of:Data("MeshAndBsp % 0 0]".utf8),in:start..<min(start+4096,end))
        else {throw Failure.corruptMesh}
        var i=header.upperBound
        while i<end && [10,13].contains(archive[i]) {i+=1}
        i+=8
        guard try read(i,2)==0xb000 else {throw Failure.corruptMesh}
        while i+6<=end {
            let code=try read(i,2), next=try i+6+read(i+2)
            guard next<=end else {throw Failure.corruptMesh}
            if code==0xb030 {
                let count=try read(i+6)
                guard i+10+12*count==next else {throw Failure.corruptMesh}
                func f(_ k:Int)throws ->Float {Float(bitPattern:UInt32(try read(k))) / 100}
                for p in stride(from:i+10,to:next,by:12) {
                    let v=try V(f(p),f(p+4),-f(p+8))
                    guard v.x.isFinite && v.y.isFinite && v.z.isFinite else {throw Failure.corruptMesh}
                    low=simd_min(low,v);high=simd_max(high,v);points.append(v)
                }
            } else if code==0xb050 {
                var p=i+10
                for _ in 0..<(try read(i+6)) {
                    guard p+24<=next else {throw Failure.corruptMesh}
                    let count=Int(archive[p+23]);p+=24
                    guard count>=3 && p+count*8<=next else {throw Failure.corruptMesh}
                    var first:UInt32=0, prev:UInt32=0
                    for j in 0..<count {
                        let id=try read(p);p+=8
                        guard id<points.count else {throw Failure.corruptMesh}
                        let cur=UInt32(id)
                        if j==0 {first=cur}
                        if j>=2 {indices.append(first);indices.append(cur);indices.append(prev)}
                        prev=cur
                    }
                }
                guard p==next && !indices.isEmpty else {throw Failure.corruptMesh}
                return
            }
            i=next
        }
        throw Failure.corruptMesh
    }
}
func show(_ mesh:Mesh, _ name:String) throws {
    guard MTLCreateSystemDefaultDevice() != nil else {throw Failure.noMetal}
    let app=NSApplication.shared
    app.setActivationPolicy(.regular)
    let rect=NSRect(x:0,y:0,width:1152,height:720)
    let window=NSWindow(contentRect:rect,styleMask:[.titled,.closable,.resizable,.miniaturizable],backing:.buffered,defer:false)
    let view=SCNView(frame:rect,options:nil);guard view.renderingAPI == .metal else {throw Failure.noMetal}
    let scene=SCNScene()
    let vertices=mesh.points.map{SCNVector3($0.x,$0.y,$0.z)}
    var normals=[V](repeating:.zero,count:vertices.count)
    for i in stride(from:0,to:mesh.indices.count,by:3) {
        let a=Int(mesh.indices[i]),b=Int(mesh.indices[i+1]),c=Int(mesh.indices[i+2])
        let n=simd_cross(mesh.points[b]-mesh.points[a],mesh.points[c]-mesh.points[a])
        normals[a]+=n;normals[b]+=n;normals[c]+=n
    }
    let ns=normals.map{v -> SCNVector3 in
        let n=simd_length_squared(v)>0 ? simd_normalize(v) : V(0,1,0)
        return SCNVector3(n.x,n.y,n.z)
    }
    let geo=SCNGeometry(sources:[SCNGeometrySource(vertices:vertices),SCNGeometrySource(normals:ns)],elements:[SCNGeometryElement(indices:mesh.indices,primitiveType:.triangles)])
    let mat=SCNMaterial();mat.isDoubleSided=true;mat.lightingModel = .lambert
    mat.diffuse.contents=NSColor(calibratedRed:0.72,green:0.79,blue:0.74,alpha:1)
    geo.materials=[mat]
    let terrain=SCNNode(geometry:geo);terrain.simdPosition = -(mesh.high+mesh.low)/2
    scene.rootNode.addChildNode(terrain)
    let radius=simd_length(mesh.high-mesh.low)/2
    let cam=SCNNode();cam.camera=SCNCamera();cam.camera?.zFar=Double(radius*12)
    cam.simdPosition=V(0,1.5,1.65)*radius;cam.look(at:SCNVector3Zero)
    scene.rootNode.addChildNode(cam)
    view.scene=scene;view.pointOfView=cam;view.allowsCameraControl=true;view.autoenablesDefaultLighting=true
    view.backgroundColor=NSColor(calibratedWhite:0.1,alpha:1)
    window.contentView=view;window.title="Archolos • "+name+"  |  Metal  |  Потяни для вращения, прокрути для масштаба"
    window.center();window.makeKeyAndOrderFront(nil);app.activate(ignoringOtherApps:true)
    let token=NotificationCenter.default.addObserver(forName:NSWindow.willCloseNotification,object:window,queue:.main){_ in NSApp.terminate(nil)}
    withExtendedLifetime(token){app.run()}
}
let target=CommandLine.arguments.dropFirst().first?.uppercased() ?? "ISLAND"
let table=try read(288)
guard archive.count>=296,archive[256..<268]==Data("PSVDSC_V2.00".utf8) else {throw Failure.invalidArchive}
var seen=0
for j in 0..<(try read(272)) {
    let i=table+j*80
    guard i+80<=archive.count else {throw Failure.invalidArchive}
    let name=String(decoding:archive[i..<i+64],as:UTF8.self).trimmingCharacters(in:.whitespaces)
    guard name.hasPrefix("ARCHOLOS_"),name.hasSuffix(".ZEN"),target=="--CHECK" || name=="ARCHOLOS_"+target+".ZEN" else {continue}
    let mesh=try Mesh(read(i+64),read(i+68));seen+=1
    print(name,mesh.points.count,"vertices",mesh.indices.count/3,"triangles")
    if target != "--CHECK" {try show(mesh,name)}
}
guard seen>0 else {throw Failure.missingWorld}
