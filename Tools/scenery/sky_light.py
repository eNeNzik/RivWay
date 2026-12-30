"""Stage and import the two calibrated CC0 lighting probes used by RivWay.

Run with --download in desktop Python, then run this file through UE's
PythonScript commandlet. A normal cook just reads the checked-in cubes.
"""
from hashlib import sha256
from pathlib import Path
import os
import sys

ROOT = Path(__file__).resolve().parents[2]
CACHE = ROOT / 'Saved/Scenery/HDRI'
DEST = '/Game/World/Lighting'
# The directional light already supplies the moving solar disc. Compress
# the 72,000:1 direct peak in the fair weather probe before convolution.
# Linear sky radiance away from the disc stays close between the two probes.
SKIES = (
    ('Clear', 'kloofendal_48d_partly_cloudy_puresky',
     '5244534e9cf5b606f2ff513aa00ddb161b0a4826ffd88a0d3bd03ac29247d198', .77, .56),
    ('Cloud', 'kloofendal_overcast_puresky',
     '312b1b04b7f10057a4f1418abc59d1166c8933cc93fc72051502edaf8d6b2fcd', .435, .91),
)


def stage(download):
    CACHE.mkdir(parents=True, exist_ok=True)
    for label, key, digest, _, _ in SKIES:
        source = CACHE / (key + '_2k.hdr')
        if download and not source.exists():
            import urllib.request
            import urllib.parse
            url = 'https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/' + source.name
            request = urllib.request.Request(url, headers={'User-Agent': 'RivWay/1.0 (Unreal racing environment)'})
            with urllib.request.urlopen(request, timeout=90) as response:
                target = urllib.parse.urlsplit(response.geturl())
                if (target.scheme, target.hostname) != ('https', 'dl.polyhaven.org'):
                    raise ValueError('Unexpected HDRI host')
                payload = response.read(8_000_000)
            if sha256(payload).hexdigest() != digest:
                raise ValueError('Unexpected HDRI data for ' + key)
            source.write_bytes(payload)
        data = source.read_bytes()
        if sha256(data).hexdigest() != digest or b'-Y 1024 +X 2048' not in data[:1024]:
            raise ValueError('Invalid HDRI ' + key)
        # Interchange derives object names from filenames in some UE releases.
        path = CACHE / ('Env_' + label + '.hdr')
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)
        print('Verified', path.name, len(data), 'bytes')


def build():
    import unreal as u
    verify = 'Verify' in os.environ.get('RIVWAY_TASK', '').split()
    if not verify:
        stage(False)
    for label, _, _, brightness, curve in SKIES:
        name = 'Env_' + label
        if not verify:
            job = u.AssetImportTask()
            for k, v in dict(filename=str(CACHE / (name + '.hdr')), destination_path=DEST,
                             automated=True, save=False, replace_existing=True,
                             replace_existing_settings=True).items():
                job.set_editor_property(k, v)
            u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([job])
        cube = u.load_asset(DEST + '/' + name)
        assert isinstance(cube, u.TextureCube), cube
        properties = dict(srgb=False, compression_settings=u.TextureCompressionSettings.TC_HDR_COMPRESSED,
                          adjust_brightness=brightness, adjust_rgb_curve=curve, max_texture_size=512)
        for key, value in properties.items():
            if not verify:
                cube.set_editor_property(key, value)
            actual = cube.get_editor_property(key)
            assert (abs(actual-value)<1.e-4 if isinstance(value,float) else actual==value), (key, actual)
        if not verify:
            assert u.EditorAssetLibrary.save_loaded_asset(cube, False)
        u.log('RIVWAY HDRI PASS ' + cube.get_path_name())


if __name__ == '__main__':
    if 'unreal' in sys.modules:
        build()
    else:
        stage('--download' in sys.argv)
