"""Synthetic coordinates only. Angular planning, independent of evidence acceptance."""
from hashlib import sha256
from itertools import product
import json
import math
from pathlib import Path
import types


def published():
    root = Path(__file__).resolve().parents[1]
    path = root / "metrics/metrics.py"
    raw = path.read_bytes()
    if sha256(raw).hexdigest() != "45559d39664f96b3bf2286f6776db3e746f6547123a86b661fbea173898b80fc":
        raise ValueError("published metrics changed")
    mod = types.ModuleType("metrics")
    mod.__file__ = str(path)
    exec(compile(raw, str(path), "exec"), mod.__dict__)
    return mod


m = published()
UNIT = ((0,0), (1,0), (1,1), (0,1))
WINDOW = ((40,40), (560,40), (560,180), (40,180))


def synthetic(width, skew, k, gap=28, panel_error=3, mark_error=2):
    def camera(u,v):
        den = 1 + skew*0.06*v
        return [100 + width*(u + skew*0.02*v)/den,
                100 + width*(9*v/16 + skew*0.01*u)/den]

    def normalized(x,y):
        u,v = x/1280, y/720
        return ((u,v), (1-u,v), (u,1-v), (1-u,1-v), (v,u), (1-v,u), (v,1-u), (1-v,1-u))[k]

    def project(x,y):
        return camera(*normalized(x,y))

    u,v = zip(*(normalized(x,y) for x,y in WINDOW))
    win = [(min(u),min(v)),(max(u),min(v)),(max(u),max(v)),(min(u),max(v))]
    return dict(photo_size=[width+300,1000], panel=[camera(*p) for p in UNIT],
                panel_error=panel_error,feature_error=mark_error,layout_error=0.5,
                text_origin=[56,60],guest_window=[40,40,560,180],
                window=[camera(*p) for p in win],
                line=[project(56.5,60.5),project(481.5,60.5)],
                guest_feature=[56.5,60.5+gap],feature=project(56.5,60.5+gap))


def intervals(data):
    w,h = data["photo_size"]
    ce,pe = map(m.scalar,(data["panel_error"],data["feature_error"]))
    corners = [m.point(p,w,h,ce) for p in data["panel"]]
    if len(corners) != 4 or len(data["line"]) != 2:
        raise ValueError("incomplete references")
    proj = m.panel.projector(w,h,[n for p in corners for n in p])
    at = m.rectify(corners,ce,pe,proj)
    return [at(m.point(p,w,h,pe)) for p in [*data["line"],data["feature"]]]


def delta(a,b):
    return a[0]-b[1], a[1]-b[0]


def bound(ab):
    return max(map(abs,ab))


def triangle(data):
    """Exact camera-coordinate area limits without decorrelating four panel errors."""
    e = m.scalar(data["feature_error"])
    points = [tuple(map(m.scalar,z)) for z in (*data["line"],data["feature"])]
    def area(offsets):
        a,b,c,d,f,g = (x+y for x,y in zip((t for z in points for t in z),offsets))
        return (c-a)*(g-b)-(d-b)*(f-a)
    # The determinant is affine in each of these six independent coordinates.
    vals = [area(z) for z in product((-e,e),repeat=6)]
    return min(vals),max(vals)


def area_sign(a,b,c,errors):
    """Conservative sign from the published signed-area bound."""
    for sign, q, e in ((1,(a,b,c),errors),(-1,(b,a,c),(errors[1],errors[0],errors[2]))):
        try:
            m.area(*q,*e)
            return sign
        except ValueError:
            pass
    return 0


def from_edge(data,rectangle,index):
    """Conditional on known screen-edge labels and a row parallel to one edge family."""
    if rectangle not in ("panel","window"):
        raise ValueError("rectangle")
    quad = data[rectangle]
    if len(quad)!=4 or index not in range(4) or len(data["line"])!=2:
        raise ValueError("edge and two markers required")
    ce = m.scalar(data["panel_error" if rectangle=="panel" else "feature_error"])
    pe = m.scalar(data["feature_error"])
    if min(ce,pe,m.scalar(data["layout_error"]))<0:
        raise ValueError("error")
    a,b = [m.point(quad[(index+i)%4],*data["photo_size"],ce) for i in range(2)]
    p,q,f = [m.point(z,*data["photo_size"],pe) for z in [*data["line"],data["feature"]]]
    if any(area_sign(a,b,z,(ce,ce,pe))!=1 for z in (p,q,f)):
        return None
    signs = tuple(area_sign(p,q,z,(pe,pe,ce)) for z in (a,b))
    if not all(signs):
        return None
    # Forward exit, opposite exit, along A->B, against A->B.
    direction = (index + {(-1,1):0, (1,-1):2, (-1,-1):1, (1,1):3}[signs])%4
    lo,hi = triangle(data)
    parity = 1 if lo>0 else -1 if hi<0 else 0
    gap = data["guest_feature"][1] - (data["text_origin"][1]+0.5)
    if abs(gap)<=data["layout_error"] or not parity:
        return None
    parity *= 1 if gap>0 else -1
    head = (1,3,1,3,2,2,0,0)
    selected = [k for k in range(8) if head[k]==direction and (-1)**k.bit_count()==parity]
    return m.panel.PANEL[selected[0]] if len(selected)==1 else None


def three_corners(data, rectangle):
    """Require two adjacent sides to agree. No missing corner fit."""
    quad = data[rectangle]
    if len(quad)!=4 or quad.count(None)!=1:
        raise ValueError("one missing corner required")
    first = (quad.index(None)+1)%4
    ce = m.scalar(data["panel_error" if rectangle=="panel" else "feature_error"])
    intact = [m.point(quad[(first+i)%4],*data["photo_size"],ce) for i in range(3)]
    if area_sign(*intact,(ce,ce,ce))!=1:
        return None
    one = from_edge(data,rectangle,first)
    two = from_edge(data,rectangle,(first+1)%4)
    return one if one==two else None


def diagnostic(data):
    """Planning-only direction check. The transverse mark must be independently identified."""
    points = intervals(data)
    a,b = triangle(data)
    sign = 1 if a > 0 else -1 if b < 0 else 0
    dy_source = data["guest_feature"][1] - (data["text_origin"][1]+0.5)
    if abs(dy_source) <= data["layout_error"]:
        sign = 0
    elif dy_source < 0:
        sign = -sign
    possible, separated = [], []
    for k,name in enumerate(m.panel.PANEL):
        p,q,_ = [m.back(k,z) for z in points]
        dx,dy = [delta(q[i],p[i]) for i in range(2)]
        if dx[1] <= 0 or not dy[0] <= 0 <= dy[1]:
            continue
        possible.append(name)
        if dx[0] <= 0 or sign != (-1)**k.bit_count():
            continue
        # Convert guest-axis lengths to rectified handheld pixel lengths.
        sx,sy = (9/16,16/9) if k&4 else (1,1)
        angle = math.degrees(math.atan2(bound(dy)*sy, dx[0]*sx))
        if angle >= 45:
            continue
        separated.append((name,angle,float(min(abs(a),abs(b)))))
    return possible, separated


def one(width,skew,gap,ce=3,pe=2):
    count = geometries = published_dir = 0
    angle, margin = [], []
    for k,name in enumerate(m.panel.PANEL):
        d = synthetic(width,skew,k,gap,ce,pe)
        _,orient = diagnostic(d)
        r = m.analyse(d)
        if len(orient)==1 and orient[0][0]==name:
            count += 1
            angle.append(orient[0][1])
            margin.append(orient[0][2])
        if r["directions"]==[name]:
            published_dir += 1
        if r["result"]=="geometry_candidate" and r["guest_to_handheld"]==name:
            geometries += 1
    return dict(directions=count,published_direction_count=published_dir,full_geometry=geometries,
                max_angle_deg=round(max(angle),3) if angle else None,
                min_abs_twice_area_px2=round(min(margin),3) if margin else None)


def study(width,skew):
    first = next((i for i in range(1,13) if one(width,skew,i)["directions"]==8),None)
    out = dict(width=width,skew=skew,first_gap_synthetic=first,
               gap12=one(width,skew,12), gap32=one(width,skew,32))
    for rectangle in ("panel","window"):
        hits = 0
        for k,name in enumerate(m.panel.PANEL):
            for corner in range(4):
                d = synthetic(width,skew,k,12)
                d[rectangle][corner] = None
                hit = three_corners(d,rectangle)
                if hit not in (name,None):
                    raise ValueError("wrong direction")
                hits += hit == name
        out[rectangle+"_one_missing_of_32"] = hits
    out["full_geometry_counts_by_equal_error"] = {
        str(e):one(width,skew,32,e,e)["full_geometry"] for e in (.1,.2,.3,.5,1,2)}
    return out


if __name__=="__main__":
    print(json.dumps([study(w,s) for w in (900,1200) for s in (0,1)],indent=2))
