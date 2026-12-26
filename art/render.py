"""Models and renders the front of the oscillator. Original work: no photographs or logos. Method and helpers from Radiophonic Studio's art/render.py.
blender -b --factory-startup -P render.py -- output_folder [name ...]"""
import bpy, math, sys, os
import numpy as np
args = sys.argv[sys.argv.index("--") + 1:]; out = os.path.abspath(args[0]); only = args[1:]
TAU = 2 * math.pi
C = bpy.context

def reset(width, height, pixels, samples=96):
    """An empty bench seen from straight above, width units wide. The light comes from the upper left, at the same slant for every picture."""
    for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
    s = C.scene; s.render.engine = "CYCLES"; s.cycles.samples = samples; s.cycles.use_denoising = True; s.cycles.seed = 1
    p = C.preferences.addons["cycles"].preferences; s.cycles.device = "CPU"
    try:                                       # ask only for NVIDIA: listing every kind of device crashes in Intel's driver on this PC
        p.compute_device_type = "OPTIX"; found = p.get_devices_for_type("OPTIX")
        for d in found: d.use = d.type == "OPTIX"
        if found: s.cycles.device = "GPU"
    except (TypeError, AttributeError): pass
    s.render.film_transparent = True; s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    s.view_settings.view_transform = "Standard"; s.view_settings.look = "None"
    s.render.resolution_x = pixels; s.render.resolution_y = round(pixels * height / width); s.render.resolution_percentage = 100
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); C.collection.objects.link(cam); s.camera = cam
    cam.location = (0, 0, 20); cam.data.type = "ORTHO"; cam.data.ortho_scale = max(width, height)
    w = s.world or bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    b = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND"); b.inputs[0].default_value = (.75, .8, .85, 1); b.inputs[1].default_value = .55
    k = max(width, height) / 2.5
    def area(at, size, power, colour):
        l = bpy.data.lights.new("l", "AREA"); l.size = size * k; l.energy = power * k * k; l.color = colour
        o = bpy.data.objects.new("l", l); C.collection.objects.link(o); o.location = [v * k for v in at]
        o.rotation_euler = (-o.location).to_track_quat("-Z", "Y").to_euler()
    area((-3.6, 4.4, 9), 3, 900, (1, .95, .87)); area((6, -3, 6), 5, 160, (.85, .92, 1))

def material(name, colour, rough=.4, metal=0., aniso=0., coat=0., glow=0., grain=None, rings=0.):
    """grain: scale of the brushing along x and y. rings: how deep the marks of the lathe are."""
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree
    b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*colour, 1); b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal; b.inputs["Coat Weight"].default_value = coat
    if glow: b.inputs["Emission Color"].default_value = (*colour, 1); b.inputs["Emission Strength"].default_value = glow
    if aniso:
        b.inputs["Anisotropic"].default_value = aniso
        g = t.nodes.new("ShaderNodeTangent"); g.direction_type = "RADIAL"; g.axis = "Z"; t.links.new(g.outputs[0], b.inputs["Tangent"])
    if grain or rings:
        c = t.nodes.new("ShaderNodeTexCoord"); v = t.nodes.new("ShaderNodeTexNoise"); v.inputs["Detail"].default_value = 3
        if grain:
            q = t.nodes.new("ShaderNodeMapping"); q.inputs["Scale"].default_value = (*grain, 1); t.links.new(c.outputs["Object"], q.inputs["Vector"]); t.links.new(q.outputs[0], v.inputs["Vector"]); v.inputs["Scale"].default_value = 1
        else:                                  # the same all the way round, so that it can turn
            l = t.nodes.new("ShaderNodeVectorMath"); l.operation = "MULTIPLY"; l.inputs[1].default_value = (1, 1, 0); t.links.new(c.outputs["Object"], l.inputs[0])
            r = t.nodes.new("ShaderNodeVectorMath"); r.operation = "LENGTH"; t.links.new(l.outputs[0], r.inputs[0])
            v.noise_dimensions = "1D"; v.inputs["Scale"].default_value = 45; t.links.new(r.outputs["Value"], v.inputs["W"])
        x = t.nodes.new("ShaderNodeMapRange"); x.inputs["From Min"].default_value = .3; x.inputs["From Max"].default_value = .7; d = .09 if grain else rings
        x.inputs["To Min"].default_value = 1 - d; x.inputs["To Max"].default_value = 1 + d; t.links.new(v.outputs[0], x.inputs["Value"])
        k = t.nodes.new("ShaderNodeVectorMath"); k.operation = "SCALE"; k.inputs[0].default_value = colour; t.links.new(x.outputs[0], k.inputs["Scale"]); t.links.new(k.outputs[0], b.inputs["Base Color"])
    return m

def flat(name, rings, z, thick, bevel, mat):
    """A flat plate: the first ring is its outline and the others are holes."""
    c = bpy.data.curves.new(name, "CURVE"); c.dimensions = "2D"; c.fill_mode = "BOTH"; c.extrude = thick / 2 - bevel; c.bevel_depth = bevel; c.bevel_resolution = 3; c.offset = -bevel
    for r in rings:
        s = c.splines.new("POLY"); s.points.add(len(r) - 1); s.use_cyclic_u = True
        for p, (x, y) in zip(s.points, r): p.co = (x, y, 0, 1)
    o = bpy.data.objects.new(name, c); C.collection.objects.link(o); o.location.z = z; c.materials.append(mat); return o

def lathe(name, profile, mat, at=(0, 0, 0), n=192, flutes=0, lid=True):
    """profile: (radius, height, depth of fluting) from the outside bottom to the middle top. Without a lid it is left open in the middle."""
    v = []; f = []
    for r, z, d in profile:
        for i in range(n):
            a = TAU * i / n; q = r - d * (.5 - .5 * math.cos(flutes * a)); v.append((q * math.cos(a), q * math.sin(a), z))
    for k in range(len(profile) - 1):
        for i in range(n): j = (i + 1) % n; f.append((k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i))
    if lid: f.append(tuple(range((len(profile) - 1) * n, len(profile) * n)))
    m = bpy.data.meshes.new(name); m.from_pydata(v, [], f); m.update(); m.materials.append(mat)
    o = bpy.data.objects.new(name, m); C.collection.objects.link(o); o.location = at
    for p in m.polygons: p.use_smooth = True
    e = o.modifiers.new("e", "EDGE_SPLIT"); e.split_angle = math.radians(35); return o

def pin(r, h, mat, at, round=.12): return lathe("pin", [(r, 0, 0), (r, h - r * round, 0), (r * (1 - round * .3), h - r * round * .3, 0), (r * (1 - round), h, 0)], mat, at)

def block(size, at, mat, bevel=.08):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at); o = C.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    b = o.modifiers.new("b", "BEVEL"); b.width = bevel; b.segments = 5; o.data.materials.append(mat)
    for p in o.data.polygons: p.use_smooth = True
    o.modifiers.new("n", "WEIGHTED_NORMAL"); return o

def floor():
    bpy.ops.mesh.primitive_plane_add(size=60); C.object.is_shadow_catcher = True

def shoot(name, whole=False):
    path = os.path.join(out, name + ".png"); C.scene.render.filepath = path; bpy.ops.render.render(write_still=True)
    if whole: return
    # Round things need a round, soft edge to their shadow.
    im = bpy.data.images.load(path); w, h = im.size; px = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(h, w, 4)
    g = ((np.arange(w) + .5) / w - .5) * 2.45; px[..., 3] *= np.clip((1.2 - np.hypot(g[None, :], g[:, None])) / .18, 0, 1) ** 1.5
    im.pixels.foreach_set(px.ravel()); im.update(); im.save(); bpy.data.images.remove(im)

circle = lambda r, n=256: [(r * math.cos(TAU * i / n), r * math.sin(TAU * i / n)) for i in range(n)]
def rounded(x0, y0, x1, y1, r, m=12):
    return [(cx + r * math.cos(a + TAU / 4 * i / m), cy + r * math.sin(a + TAU / 4 * i / m)) for cx, cy, a in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, TAU / 4), (x0 + r, y0 + r, TAU / 2), (x1 - r, y0 + r, TAU * .75)) for i in range(m + 1)]
ALU = (.74, .75, .755)

# The fixed front, in the window's own measure: 960 x 800, y downwards. A unit here is 100 of those.
X = lambda x: (x - 480) / 100
Y = lambda y: (400 - y) / 100
def box(x, y, w, h, r): return rounded(X(x), Y(y + h), X(x + w), Y(y), r / 100)
def round_hole(x, y, r): return [(X(x) + a, Y(y) + b) for a, b in circle(r / 100)]

def screw(x, y, turn, r=.085):
    """A countersunk aluminium screw. Each stands as it was left, so no two slots are alike."""
    lathe("sink", [(r * 1.22, .001, 0), (r * 1.2, .004, 0), (r * 1.02, .002, 0)], material("sink", (.05, .05, .05), .6), (X(x), Y(y), 0))
    lathe("head", [(r, 0, 0), (r, .012, 0), (r * .93, .026, 0), (r * .5, .036, 0), (.004, .038, 0)], material("screw", (.86, .87, .87), .2, 1, aniso=.5), (X(x), Y(y), 0))
    o = block((r * 1.72, r * .26, .02), (X(x), Y(y), .032), material("slot", (.012, .012, .012), .9), .002); o.rotation_euler.z = math.radians(turn)

def front():
    reset(9.6, 8, 1920, 192)
    bpy.ops.mesh.primitive_plane_add(size=30, location=(0, 0, -.3)); C.object.data.materials.append(material("gap", (.004, .004, .004), .9))
    alu = material("front", (.47, .48, .475), .46, 1, grain=(.55, 95)); black = material("side", (.026, .029, .032), .5, .7, grain=(.55, 95))
    lacquer = material("lacquer", (.004, .004, .0045), .3, coat=.25); cream = material("cream", (.60, .49, .27), .8, glow=.16)
    # Two plates with a gap between, the dial and the meter sunk into the first.
    flat("plate", [box(3, 3, 634, 794, 5), round_hole(320, 365, 146), box(229, 40, 182, 106, 6)], -.07, .14, .02, alu)
    flat("additions", [box(641, 3, 316, 794, 5)], -.07, .14, .02, black)
    for x, y, a in ((20, 20, 22), (620, 20, -58), (20, 780, 74), (620, 780, -13), (656, 17, -36), (944, 17, 51), (656, 783, 8), (944, 783, 83)): screw(x, y, a)
    # The dial: a lacquered rim, its lit face, and a spun disc that the pointer comes out of.
    R = 1.52; at = (X(320), Y(365), 0)
    lathe("rim", [(R, 0, 0), (R, .07, 0), (R * .985, .10, 0), (R * .935, .10, 0), (R * .915, .07, 0), (R * .91, -.06, 0)], lacquer, at, lid=False)
    lathe("face", [(R * .93, -.06, 0), (R * .93, -.05, 0), (.004, -.05, 0)], cream, at)
    lathe("disc", [(R * .45, -.05, 0), (R * .45, -.01, 0), (R * .435, .005, 0), (.004, .005, 0)], material("disc", (.5, .51, .515), .38, 1, aniso=.75, rings=.05), at)
    # The meter: a ribbed case round a sunken, lit face.
    case = material("case", (.40, .41, .405), .4, 1); flat("case", [box(215, 26, 210, 160, 11), box(229, 40, 182, 106, 6)], .05, .16, .025, case)
    flat("lip", [box(226.5, 37.5, 187, 111, 8), box(229.5, 40.5, 181, 105, 6)], .12, .06, .008, lacquer)
    flat("paper", [box(226, 37, 188, 112, 2)], -.06, .02, .004, cream)
    for y in range(154, 182, 5): block((1.92, .016, .03), (X(320), Y(y), .128), material("groove", (.02, .02, .02), .8), .004)
    # Rims for the two lamps. The window lights them.
    for x, y, r in ((552, 446, 8), (930, 106, 5.5)):
        lathe("ring", [(r / 100 + .035, 0, 0), (r / 100 + .035, .03, 0), (r / 100 + .02, .05, 0), (r / 100 + .004, .045, 0), (r / 100, .01, 0)], material("ring", (.82, .82, .81), .22, 1, aniso=.4), (X(x), Y(y), 0), lid=False)
        lathe("well", [(r / 100, .046, 0), (r / 100 * .99, .047, 0)], lacquer, (X(x), Y(y), 0))

def turned(o, step, steps, flutes):
    e = bpy.data.objects.new("e", None); C.collection.objects.link(e)
    for p in o: p.parent = e
    e.rotation_euler.z = -TAU / flutes * step / steps                     # clockwise

def bakelite(): return material("bakelite", (.010, .0095, .009), .3, coat=.3)

def knob(step):
    """Black Bakelite with 24 flutes, so ten pictures of one flute's turn show it at any angle with the light standing still. The window paints the white mark.
    The top is a shallow dome: a hollow one catches the light in a streak that looks like a second mark."""
    reset(2.45, 2.45, 300); floor()
    turned([lathe("body", [(1, 0, 0), (1, .07, 0), (.985, .1, 0), (.93, .13, 0), (.92, .14, .07), (.88, .62, .07), (.865, .67, .055), (.84, .70, .03), (.81, .715, 0), (.77, .722, 0), (.5, .733, 0), (.25, .738, 0), (.004, .74, 0)], bakelite(), n=768, flutes=24)], step, 10, 24)

def hub(step):
    """The knob in the middle of the dial, with a window for the reading. 48 flutes, so eight pictures."""
    reset(2.45, 2.45, 440); floor()
    turned([lathe("body", [(1, 0, 0), (1, .24, .04), (.975, .30, .03), (.94, .33, 0), (.82, .335, 0), (.785, .31, 0), (.77, .2, 0)], bakelite(), n=1152, flutes=48, lid=False),
            lathe("window", [(.773, .2, 0), (.77, .205, 0), (.004, .205, 0)], material("window", (.004, .004, .0045), .6))], step, 8, 48)

def thumb():
    """A little aluminium knob for the sliders, which would be lost in black on the black plate."""
    reset(2.45, 2.45, 120); floor(); body = material("knurl", (.56, .57, .575), .32, 1); top = material("top", (.62, .63, .635), .33, 1, aniso=.8, rings=.05)
    lathe("body", [(1, 0, 0), (1, .1, .05), (.95, .60, .05), (.86, .68, .03), (.80, .70, 0)], body, n=720, flutes=36, lid=False); lathe("top", [(.805, .70, 0), (.79, .712, 0), (.74, .712, 0), (.72, .68, 0), (.004, .665, 0)], top)

def lever(up):
    reset(2.45, 2.45, 160); floor(); nickel = material("nut", (.17, .175, .18), .3, 1); bright = material("bat", (.84, .85, .85), .18, 1)
    lathe("washer", [(.8, 0, 0), (.8, .05, 0), (.77, .07, 0), (.3, .07, 0)], material("washer", (.36, .37, .375), .38, 1, aniso=.6)); flat("nut", [[(.62 * math.cos(TAU * i / 6), .62 * math.sin(TAU * i / 6)) for i in range(6)]], .16, .2, .03, nickel)
    lathe("collar", [(.42, .2, 0), (.42, .38, 0), (.38, .42, 0), (.27, .42, 0), (.25, .3, 0)], nickel)
    n = 48; bat = lathe("bat", [(.11, 0, 0), (.12, .4, 0), (.2, 1.05, 0), (.22, 1.2, 0), (.2, 1.32, 0), (.13, 1.4, 0), (.004, 1.42, 0)], bright, (0, 0, .25), n)
    bat.rotation_euler.x = math.radians(-34 if up else 34)

def button(down):
    reset(2.45, 2.45, 150); floor(); z = .02 if down else .3
    lathe("collar", [(1, 0, 0), (1, .16, 0), (.95, .22, 0), (.80, .22, 0), (.77, .18, 0), (.77, .02, 0)], material("collar", ALU, .3, 1, aniso=.6), lid=False)
    lathe("well", [(.775, .02, 0), (.77, .025, 0), (.004, .025, 0)], material("well", (.01, .01, .01), .8))
    lathe("cap", [(.70, 0, 0), (.70, z, 0), (.66, z + .05, 0), (.56, z + .055, 0), (.004, z + .03, 0)], material("cap", (.55, .035, .02) if down else (.78, .79, .79), .3, 1, aniso=.7, rings=.05, glow=.25 if down else 0))

jobs = {"front": front, "thumb": thumb, "lever_up": lambda: lever(True), "lever_down": lambda: lever(False), "button_up": lambda: button(False), "button_down": lambda: button(True)}
jobs.update({"knob%d" % i: (lambda i=i: knob(i)) for i in range(10)}); jobs.update({"hub%d" % i: (lambda i=i: hub(i)) for i in range(8)})
for n, f in jobs.items():
    if not only or n in only: f(); shoot(n, n == "front")
