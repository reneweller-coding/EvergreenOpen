"""Paints Evergreen Open's few detail textures with the local image generator and packs them for the renderer.

    python G:\\Tools\\Games\\gpu_card.py run --label "Evergreen textures" --timeout 1800 -- ^
        python tools\\make_textures.py [--force NAME ...] [--pack-only]

FLUX.2-dev runs in WSL2 through G:\\Tools\\Games\\DarkConcordance\\tools\\flux_wsl.py (always wrapped in the GPU card,
see G:\\Tools\\Games\\GPU_CARD_README.md). Each picture is painted once into work/flux/raw/<name>.jpg (1024 px; the
source, kept out of git), then made seamless (opposite edges cross-faded), scaled to 512 px and its light evened out.

Only the brightness of a painting is used, never its colours: the game keeps its own palette and the paintings add
the brush detail. Two packs (RGBA, 512 x 512, PNG) in assets/textures:

    ground_detail.png   R fairway turf, G rough meadow, B bunker sand, A mountain rock and snow
    nature_detail.png   R tree bark, G leaf clumps, B water ripples (a height field: the shader takes its slope),
                        A blossom clumps

Each channel is centred on 0.5 (the average brightness) so the shader multiplies by 0.5 + k * (t - 0.5).
"""
import argparse
import json
import os
import subprocess
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
RAW = os.path.join( ROOT, "work", "flux", "raw" )
OUT = os.path.join( ROOT, "assets", "textures" )
FLUX = "/mnt/g/Tools/Games/DarkConcordance/tools/flux_wsl.py"
WSL_PYTHON = "~/miniconda3/envs/flux/bin/python"

STYLE = ( "seamless tileable texture, hand-painted stylized game art, soft gouache brush strokes, cosy storybook "
          "style, top-down orthographic view filling the whole frame, flat even lighting, no shadows, no horizon, no "
          "perspective, no text, no logo" )

# name: (prompt, seed)
PAINTINGS = {
    "turf": ( "Close-cropped golf fairway turf, short soft grass blades in many gentle greens, tiny clover leaves, "
              "subtle mottling. " + STYLE, 11 ),
    "meadow": ( "Long meadow grass seen from above, soft tufts and swaying blades, scattered tiny wildflowers in "
                "white and yellow, gentle variation. " + STYLE, 12 ),
    "sand": ( "Fine golf bunker sand texture, evenly spread soft parallel rake furrows and tiny grains, no tools, no "
              "objects, no stones, warm pale beige, uniform pattern edge to edge. " + STYLE, 21 ),
    "rock": ( "Close-up of a flat grey granite rock surface with cracks and small patches of snow in them, soft painted "
              "facets, uniform pattern edge to edge, no mountains, no sky. " + STYLE, 24 ),
    "bark": ( "Tree bark of an old oak, vertical furrows and ridges, soft painted strokes, warm browns. " + STYLE, 15 ),
    "leaves": ( "Dense canopy of round leaves seen from above, overlapping leaf clumps, soft painted highlights and "
                "darker gaps. " + STYLE, 16 ),
    "ripples": ( "Open water surface texture, many small soft wavelets and gentle overlapping ripples evenly spread "
                 "edge to edge, no plants, no shore, no objects, painted as smooth light and dark bands, monochrome grey. "
                 + STYLE, 23 ),
    "blossom": ( "Cherry blossom clusters seen from above, many small five-petal flowers in soft clumps, gentle "
                 "petals. " + STYLE, 18 ),
}

PACKS = {
    "ground_detail.png": ( "turf", "meadow", "sand", "rock" ),
    "nature_detail.png": ( "bark", "leaves", "ripples", "blossom" ),
}


def linux( p ):
    p = os.path.abspath( p ).replace( "\\", "/" )
    return "/mnt/%s%s" % ( p[0].lower(), p[2:] )


def paint( names ):
    """Paints the missing raw pictures in one batch (the model loads once)."""
    tasks = []
    for n in names:
        out = os.path.join( RAW, n + ".jpg" )
        if os.path.exists( out ):
            continue
        prompt, seed = PAINTINGS[n]
        tasks.append( { "prompt": prompt, "out": out.replace( "\\", "/" ), "width": 1024, "height": 1024, "seed": seed,
                        "steps": 24 } )
    if not tasks:
        return
    os.makedirs( RAW, exist_ok=True )
    spec = os.path.join( ROOT, "work", "flux", "tasks.json" )
    with open( spec, "w", encoding="utf-8" ) as f:
        json.dump( tasks, f, indent=1 )
    subprocess.run( ["wsl.exe", "-d", "Ubuntu-22.04", "--", "bash", "-lc",
                     "cd /tmp && nice -n 10 %s %s %s" % ( WSL_PYTHON, FLUX, linux( spec ) )], check=False )


def blur( a, sigma ):
    """Gaussian blur with wrap-around (the tiles repeat), via the FFT."""
    h, w = a.shape
    fy = np.fft.fftfreq( h )[:, None]
    fx = np.fft.rfftfreq( w )[None, :]
    kernel = np.exp( -2.0 * ( np.pi * sigma ) ** 2 * ( fx * fx + fy * fy ) )
    return np.fft.irfft2( np.fft.rfft2( a ) * kernel, s=( h, w ) )


def seamless( a, band ):
    """Cross-fades each edge's last `band` pixels into the opposite edge and crops them: the result tiles."""
    def axis0( x ):
        n = x.shape[0]
        t = np.linspace( 0.0, 1.0, band, endpoint=False )[:, None]
        out = x[: n - band].copy()
        out[:band] = x[n - band:] * ( 1.0 - t ) + x[:band] * t
        return out
    a = axis0( a )
    return axis0( a.T ).T


def channel( name, size=512 ):
    """One painting as a tiling, light-evened brightness channel centred on 0.5."""
    im = Image.open( os.path.join( RAW, name + ".jpg" ) ).convert( "L" )
    a = np.asarray( im, dtype=np.float64 ) / 255.0
    a = seamless( a, a.shape[0] // 8 )
    a = np.asarray( Image.fromarray( ( np.clip( a, 0, 1 ) * 255 ).astype( np.uint8 ) ).resize( ( size, size ), Image.LANCZOS ),
                    dtype=np.float64 ) / 255.0
    a = a - blur( a, size / 6.0 ) + a.mean()          # no large light and dark areas: only the brush detail
    a = ( a - a.mean() ) / max( a.std(), 1e-4 ) * 0.16 + 0.5
    return np.clip( a, 0.0, 1.0 )


def pack():
    os.makedirs( OUT, exist_ok=True )
    for out, names in PACKS.items():
        if not all( os.path.exists( os.path.join( RAW, n + ".jpg" ) ) for n in names ):
            print( "missing paintings for", out )
            continue
        rgba = np.stack( [channel( n ) for n in names], axis=-1 )
        Image.fromarray( ( rgba * 255 + 0.5 ).astype( np.uint8 ), "RGBA" ).save( os.path.join( OUT, out ), optimize=True )
        print( "wrote", os.path.join( OUT, out ) )


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument( "--force", nargs="*", default=[], help="paint these again" )
    ap.add_argument( "--pack-only", action="store_true", help="only pack the paintings there are" )
    a = ap.parse_args()
    for n in a.force:
        p = os.path.join( RAW, n + ".jpg" )
        if os.path.exists( p ):
            os.remove( p )
    if not a.pack_only:
        paint( list( PAINTINGS ) )
    pack()
    return 0


if __name__ == "__main__":
    sys.exit( main() )
