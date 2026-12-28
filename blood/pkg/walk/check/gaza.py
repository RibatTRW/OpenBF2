"""Reads the game's archives for the walk check: object templates, placed objects, materials, meshes.

Everything it unpacks goes to a folder the caller names, outside the repository.
"""
import math, os, re, zipfile

LEVEL = 'levels/gaza_2/'
SIDES = ('kits/hamas/', 'kits/idf/', 'soldiers/pr_hamas/', 'soldiers/pr_idf/')


class Game:
    # What the engine gives a material its file says nothing about.
    MATERIAL = {'friction': 1.0, 'elasticity': 0.0, 'resistance': 0.01, 'barbed': 0}

    def __init__(self, data):
        self.root = os.path.join(data, 'mods/pr') if os.path.isdir(os.path.join(data, 'mods/pr')) else data
        content = os.path.join(self.root, 'content')
        names = sorted(n for n in os.listdir(content) if n.startswith('objects_') and n.endswith('_server.zip'))
        paths = [os.path.join(content, n) for n in names] + [os.path.join(self.root, LEVEL, 'objects_server.zip')]
        self.zips = [zipfile.ZipFile(p) for p in paths]
        self.common = zipfile.ZipFile(os.path.join(content, 'common_server.zip'))
        self.level = zipfile.ZipFile(os.path.join(self.root, LEVEL, 'server.zip'))
        self.meshes = {}      # mesh name -> (zip, member)
        self.templates = {}   # template name -> {'kind', 'mesh', 'materials', 'words'}
        for z in self.zips:
            for n in z.namelist():
                if n.lower().endswith('.collisionmesh'):
                    self.meshes[os.path.basename(n)[:-len('.collisionmesh')].lower()] = (z, n)
        for z in self.zips + [self.common, self.level]:
            for n in z.namelist():
                if n.lower().endswith(('.con', '.tweak', '.inc')):
                    self.scan(z.read(n).decode('latin1'))

    def scan(self, text):
        here = None
        for line in text.splitlines():
            w = line.replace('"', ' ').split()
            if not w or not w[0].lower().startswith('objecttemplate.'):
                continue
            verb = w[0].lower()[len('objecttemplate.'):]
            if verb in ('create', 'activesafe', 'active') and len(w) > 1:
                name = w[-1].lower()
                here = self.templates.setdefault(name, {'kind': '', 'mesh': None, 'materials': {}, 'words': set()})
                if len(w) > 2:
                    here['kind'] = w[1].lower()
            elif here is not None:
                if verb in ('collisionmesh', 'setcollisionmesh') and len(w) > 1:
                    here['mesh'] = w[1].lower()
                elif verb == 'mapmaterial' and len(w) > 3:
                    here['materials'][int(w[1])] = int(w[-1])
                here['words'].update(x.lower() for x in w[1:])

    def placed(self):
        """The level's static objects in file order: (template, position, (yaw, pitch, roll))."""
        out = []
        for line in self.level.read('staticobjects.con').decode('latin1').splitlines():
            w = line.split()
            if not w:
                continue
            verb = w[0].lower()
            if verb == 'object.create':
                out.append([w[1].lower(), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0)])
            elif verb == 'object.absoluteposition':
                out[-1][1] = tuple(float(x) for x in w[1].split('/'))
            elif verb == 'object.rotation':
                out[-1][2] = tuple(float(x) for x in w[1].split('/'))
        return out

    def used_meshes(self):
        """Every mesh a template of the level can reach: what it places, spawns, carries and fires."""
        seeds = set()
        for n in self.level.namelist():
            if n.lower().endswith('.con'):
                seeds.update(re.findall(r'[\w.\-]+', self.level.read(n).decode('latin1').lower()))
        for z in self.zips:
            for n in z.namelist():
                # The level's two sides, whose kits and soldiers its scripts name at run time.
                if z is self.zips[-1] or n.lower().startswith(SIDES):
                    seeds.add(os.path.basename(n).split('.')[0].lower())
        todo = [s for s in seeds if s in self.templates]
        seen = set(todo)
        while todo:
            for w in self.templates[todo.pop()]['words']:
                if w in self.templates and w not in seen:
                    seen.add(w)
                    todo.append(w)
        wanted = {self.templates[t]['mesh'] for t in seen} | (seen & set(self.meshes))
        return seen, sorted(m for m in wanted if m in self.meshes), sorted(m for m in wanted if m and m not in self.meshes)

    def materials(self):
        """Material number -> its friction, elasticity, resistance and whether it is barbed wire."""
        out, here = {}, None
        for n in sorted(self.common.namelist()):
            if not n.lower().startswith('material/') or not n.lower().endswith('.con'):
                continue
            for line in self.common.read(n).decode('latin1').splitlines():
                w = line.split()
                if len(w) < 2:
                    continue
                verb = w[0].lower()
                if verb == 'material.active':
                    here = out.setdefault(int(w[1]), dict(self.MATERIAL))
                elif here is not None and verb in ('material.friction', 'material.elasticity', 'material.resistance'):
                    here[verb[len('material.'):]] = float(w[1])
                elif here is not None and verb == 'material.isbarbwire':
                    here['barbed'] = int(w[1])
        return out

    def unpack_mesh(self, name, folder):
        z, member = self.meshes[name]
        path = os.path.join(folder, name + '.collisionmesh')
        if not os.path.exists(path):
            with open(path, 'wb') as f:
                f.write(z.read(member))
        return path
