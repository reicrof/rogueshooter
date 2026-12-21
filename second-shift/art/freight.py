"""Loose, pivot-centred stock for the station's Fieldwork physics scene."""
from math import cos, sin, tau
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).parent))
from create_shift import (Mesh, paint, finish, export, coal, cream, iron, zinc, teal, red, amber)

pine = paint("Pine", "b97c4a")
oak = paint("Endgrain", "905336")
umber = paint("Dunnage", "573c35")
ochre = paint("Tool yellow", "e79830", .3, .52)
rubber = paint("Power cable", "292537", .06, .6)


def crate():
    m = Mesh('Crate')
    m.box(umber, (0, 0, 0), (.688, .688, .67))
    for side in (-1, 1):
        for i in range(5):
            u = (i-2)*.133
            board = oak if i in (1, 4) else pine
            m.box(board, (0, side*.349, u), (.674,.017,.125))
            m.box(board, (side*.349, 0, u), (.017,.674,.125))
            m.box(board, (u, 0, side*.34), (.125,.687,.019))
        for s in (-1, 1):
            m.box(pine, (0, side*.356, s*.335), (.757,.047,.09))
            m.box(oak, (side*.353, 0, s*.335), (.051,.668,.09))
            m.box(pine, (s*.334, side*.357, 0), (.086,.045,.583))
            m.box(oak, (side*.356, s*.299, 0), (.048,.074,.583))
            for z in (-.334, .334):
                m.tube(iron, (s*.33, side*.378, z), (s*.33, side*.384, z), .015, n=8)
            # The two galvanized straps continue across the lid and base.
            m.box(iron, (side*.379, s*.196, 0), (.009,.047,.745))
            m.box(iron, (0, s*.196, side*.358), (.741,.047,.025))
            m.box(zinc, (side*.381, s*.196, .13), (.012,.058,.062))
        m.box(pine, (0,side*.366,0), (.723,.02,.082), (0,side*44,0))
        m.box(cream, (.145,side*.379,.161), (.198,.009,.123))
        for j, w in enumerate((.14,.083,.12)):
            m.box(coal,(.13,side*.385,.191-j*.03),(w,.005,.012))
        for j in (-1, 1):
            m.box(coal,(side*.364, .058*j, .02),(.01,.019,.116))
            for k in (-1,1):
                m.box(coal,(side*.364,.058*j+.019*k,.068),(.01,.018,.066),(k*42,0,0))
    finish(m)


def drum():
    m = Mesh('Drum')
    m.tube(red,(0,0,-.426),(0,0,.426),.292,n=32)
    for z in (-.432,-.176,.176,.432):
        m.tube(iron,(0,0,z-.014),(0,0,z+.014),.308,n=32)
        m.tube(zinc,(0,0,z+.006),(0,0,z+.015),.309,n=32)
    m.tube(cream,(0,0,.205),(0,0,.296),.294,n=32)
    m.tube(coal,(0,0,-.277),(0,0,-.23),.294,n=32)
    for s in (-1,1):
        m.tube(iron,(0,0,s*.438),(0,0,s*.449),.263,n=32)
        m.tube(red,(0,0,s*.448),(0,0,s*.45),.244,n=32)
        m.tube(coal,(s*.17,0,.45),(s*.17,0,.457),.039,n=12)
        m.tube(zinc,(s*.17,0,.454),(s*.17,0,.465),.027,n=6)
        m.box(cream,(0,s*.292,0),(.147,.014,.147),(0,45,0))
        m.box(coal,(0,s*.301,.018),(.024,.008,.065))
        m.box(coal,(0,s*.301,-.042),(.024,.008,.018))
    finish(m)


def reel():
    m = Mesh('Reel')
    m.tube(umber,(0,0,-.266),(0,0,.266),.225,n=24)
    for i in range(12):
        z = -.251+i*.0454
        m.tube(rubber,(0,0,z),(0,0,z+.029),.294,n=24)
        m.tube(iron,(0,0,z+.029),(0,0,z+.0455),.283,n=24)
    for s in (-1,1):
        m.tube(oak,(0,0,s*.275),(0,0,s*.312),.401,n=24)
        m.tube(pine,(0,0,s*.312),(0,0,s*.317),.378,n=24)
        m.tube(teal,(0,0,s*.317),(0,0,s*.322),.158,n=20)
        m.tube(iron,(0,0,s*.321),(0,0,s*.328),.089,n=16)
        m.tube(coal,(0,0,s*.325),(0,0,s*.33),.064,n=14)
        for i in range(8):
            a = tau*i/8
            x,y = .117*cos(a),.117*sin(a)
            m.tube(zinc,(x,y,s*.32),(x,y,s*.329),.016,n=6)
            if i%2:
                m.box(umber,(.249*cos(a),.249*sin(a),s*.319),(.161,.039,.008),(0,0,45*i))
    finish(m)


def toolbox():
    m = Mesh('Toolbox')
    m.solid(ochre,(0,0,-.018),(.536,.30,.244),.13,.16,n=16)
    m.box(iron,(0,0,.033),(.542,.311,.015))
    m.box(coal,(0,0,-.131),(.533,.298,.028))
    for s in (-1,1):
        m.box(iron,(s*.104,0,.124),(.023,.043,.055))
        m.box(zinc,(s*.179,-.157,.019),(.047,.017,.101))
        m.box(coal,(s*.18,-.169,.027),(.023,.016,.047))
        for i in range(3):
            m.box(umber,(s*.269,.061*(i-1),-.039),(.009,.016,.078))
    m.tube(coal,(-.12,0,.147),(.12,0,.147),.022,n=10)
    m.box(cream,(0,-.152,-.057),(.17,.01,.073))
    for i in (-1,0,1):
        m.box(red,(i*.039,-.159,-.057),(.019,.007,.053),(0,-26,0))
    finish(m)


crate()
drum()
reel()
toolbox()
export(Path(__file__).resolve().parents[1]/"assets/freight.glb")
