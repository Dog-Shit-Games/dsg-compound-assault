"""Seeded relief, colour and material layers for the Sirocco basin, north at top."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter


def smooth(low, high, a):
    t = np.clip((a-low)/(high-low), 0, 1)
    return t*t*(3-2*t)


def noise(rng, n, scale):
    side = max(2, round(1024 / scale))
    a = rng.standard_normal((side, side), dtype=np.float32)
    return np.asarray(Image.fromarray(a).resize((n, n), Image.Resampling.BICUBIC))


def road_map(spec, n, extra=0, tracks=False):
    image = Image.new("L", (n, n))
    draw = ImageDraw.Draw(image)
    for width, line in spec["roads"]:
        coords = [(round((x+512)*n/1024), round((512-z)*n/1024)) for x, z in line]
        size = max(1, round((width + extra)*n/1024))
        if tracks:
            # Two worn wheel lines on each side of the central crown.
            for a, b in zip(coords, coords[1:]):
                dx, dy = b[0]-a[0], b[1]-a[1]
                for offset in (-2.2, -0.65, 0.65, 2.2):
                    k = offset*n/1024 / np.hypot(dx, dy)
                    draw.line([(x-dy*k, y+dx*k) for x, y in (a,b)], 255, max(1, n//2048))
        else:
            draw.line(coords, 255, width=size, joint="curve")
    return image


def relief(spec):
    n = spec["cells"]
    rng = np.random.default_rng(spec["seed"])
    z, x = np.mgrid[-512:512:2, -512:512:2].astype(np.float32)
    # The central construction pad stays level, including a shoulder beyond the walls.
    dist = np.hypot(np.maximum(abs(x)-97, 0), np.maximum(abs(z)-79, 0))
    rim = smooth(85, 385, dist)
    macro = noise(rng,n,115)
    folds = noise(rng,n,44)
    rock = noise(rng,n,16)
    wadi = np.exp(-((x+180+40*np.sin(z/63)+9*folds)/17)**2)
    rise = rim*(48+17*macro+6*folds+3*rock+noise(rng,n,7)*0.85)
    rise += (2.5*folds + 0.7*rock - 5*wadi) * smooth(0,95,dist)
    for _, _, a, b, _, width, depth in spec["structures"]:
        if abs(a) > 90 or abs(b) > 72:
            rise *= smooth(0,30,np.hypot(np.maximum(abs(x-a)-width/2-3,0),
                                        np.maximum(abs(z-b)-depth/2-3,0)))
    for a,b in spec["attackers"]:
        rise *= smooth(4,20,np.hypot(x-a,z-b))
    access = np.asarray(road_map(spec,n,10).filter(ImageFilter.GaussianBlur(3)),np.float32)[::-1]/255
    rise *= 1-0.88*access
    return np.round(spec["plateau"]+rise,3).astype("<f4")


def raster(spec, heights, folder, data, template):
    n = 2048
    rng = np.random.default_rng(spec["seed"]+1)
    def field(scale):
        return noise(rng,n,scale)
    def blur(im, radius):
        return np.asarray(im.filter(ImageFilter.GaussianBlur(radius)),np.float32)/255
    def enlarge(a):
        return np.asarray(Image.fromarray(a).resize((n,n),Image.Resampling.BICUBIC))
    stone = field(7)
    dust = field(33)
    grain = field(1.5)
    fleck = field(0.5)
    apron = Image.new("L",(n,n))
    draw = ImageDraw.Draw(apron)
    for _,_,x,z,_,w,d in spec["structures"]:
        if abs(x) < 90 and abs(z) < 72:
            draw.rectangle([(1024+2*x-w-3,1024-2*z-d-3),(1024+2*x+w+3,1024-2*z+d+3)],255)
    for x,z,w,d in spec["paving"]:
        draw.rectangle([(1024+2*x-w,1024-2*z-d),(1024+2*x+w,1024-2*z+d)],255)
    pads = blur(apron,0.7)
    roadway = road_map(spec,n)
    road = smooth(0.24,0.74,blur(roadway,1.9)+0.105*grain+0.12*stone)
    shoulder = blur(road_map(spec,n,4),3)
    tracks = blur(road_map(spec,n,tracks=True),0.65)*road
    dz, dx = np.gradient(heights,2)
    slope = enlarge(np.hypot(dz,dx)[::-1])
    outcrop = smooth(0.38,0.62,slope + 0.14*stone + 0.045*grain)
    concrete = np.maximum(road,pads)
    gravel = np.maximum(shoulder, smooth(0.45,1.15,0.55*dust+stone*0.4+grain*0.18))
    # Layer 0 is black, the remaining three use the RGB channels of the layer mask.
    kinds = np.where(concrete>0.5,2,np.where(outcrop>0.5,3,np.where(gravel>0.5,0,1)))
    mask = np.array([[0,0,0,255],[255,0,0,255],[0,255,0,255],[0,0,255,255]],np.uint8)[kinds]
    Image.fromarray(np.array([[127,127,127],[222,155,80],[255,0,255],[0,0,0]],np.uint8)[kinds]).save(folder/"mask.png")
    shade = 7*field(90)+7*dust+5*stone+4*grain+4*fleck
    hue = np.array([193,157,115],np.float32) + shade[:,:,None]
    def mix(weight, color, tone):
        hue[:] += weight[:,:,None]*(np.array(color,np.float32)+tone[:,:,None]-hue)
    mix(gravel,[165,140,111],shade)
    mix(outcrop,[139,112,91],shade*1.32)
    mix(pads,[168,158,142],shade*0.5)
    mix(road,[104,97,84],shade*0.72-19*tracks)
    sat = Image.fromarray(np.clip(hue,0,255).astype(np.uint8))
    sat.resize((512,512)).save(data.parent/"outside_lco.png")
    sat.save(folder/"sat.png")
    normal = np.stack((-dx,-dz,np.ones_like(dx)),axis=-1)[::-1]
    normal /= np.linalg.norm(normal,axis=-1,keepdims=True)
    norm = Image.fromarray(np.rint(127.5*(normal+1)).astype(np.uint8))
    norm.save(data.parent/"global_nohq.png")
    mid = np.clip(127+11*stone+13*grain+8*fleck,0,255).astype(np.uint8)
    Image.fromarray(mid).resize((1024,1024)).convert("RGB").save(data.parent/"sirocco_mco.png")
    # Each tile covers 240 m with an extra 8 m of texture on every side.
    # Keep the UV origin in sync with the 16 px pad at 2 pixels per metre.
    images = {"s_{}_lco": np.asarray(sat), "m_{}_lca": mask,
              "n_{}_nohq": np.asarray(norm.resize((n,n), Image.Resampling.BICUBIC))}
    tail = 480*5 + 16 - n
    for key, array in images.items():
        padded = np.pad(array, ((16, tail), (16, tail), (0, 0)), mode="edge")
        for x in range(5):
            for y in range(5):
                tile = padded[480*y:480*y+512,480*x:480*x+512]
                name = key.format(f"{x:03}_{y:03}")
                Image.fromarray(tile).save(data/(name+".png"))
    materials = []
    for x in range(5):
        for y in range(5):
            tag = f"{x:03}_{y:03}"
            mat = data/("p_"+tag.replace("_","-")+"_l00_l01_l02_l03.rvmat")
            text = template.replace("@TILE@",tag).replace("@U@",str((8-240*x)/256))
            mat.write_bytes(text.replace("@V@",str((1032-240*y)/256)).encode("ascii"))
            materials.append(str(mat.relative_to(folder)).replace("/", "\\"))
    return materials
