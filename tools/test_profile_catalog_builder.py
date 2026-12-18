import copy
import hashlib
import json
from pathlib import Path
import struct
import tempfile
import unittest
import zipfile
from profile_catalog_builder import build, decode_definition, profile_string
from scs_catalog_archives import Archive, cityhash

class CatalogTests(unittest.TestCase):
    def test_profile_string_forms(self):
        for encoded,expected in [('mitsfits','mitsfits'),('"mitsfits"','mitsfits'),
                                 ('"John Alone"','John Alone'),('"Kým"','Kým'),
                                 (r'"K\xc3\xbdm"','Kým'),(r'"A\"B"','A"B')]:
            with self.subTest(encoded=encoded):
                self.assertEqual(profile_string('SiiNunit\r\n{\r\n profile_name: '+encoded+' // comment\r\n}', 'profile_name'),expected)
        self.assertEqual(profile_string('map_path: "/map/usa.mbd"','map_path'),'/map/usa.mbd')
        self.assertEqual(profile_string('// profile_name: wrong\nprofile_name: mitsfits','profile_name'),'mitsfits')
        for text in ['profile_name: "unfinished','profile_name: mitsfits extra',
                     'profile_name: mitsfits\nprofile_name: Other',r'profile_name: "bad\xGG"']:
            with self.subTest(text=text),self.assertRaises(ValueError): profile_string(text,'profile_name')

    def test_cityhash_reference_vectors(self):
        for text,expected in [(b'',0x9ae16a3b2f90404f),(b'abc',0x3a912f483a4ece31),(b'def/city.sii',0x9a5cb1ebaac98229),(b'x'*17,0xccde5b4c17d97655),(b'x'*33,0x83d2f4e954e9c837),(b'y'*100,0x07a9c72386a250d6)]:
            self.assertEqual(cityhash(text),expected)

    def test_modified_zip_header_and_corruption(self):
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'map.scs'
            with zipfile.ZipFile(path,'w',compression=zipfile.ZIP_DEFLATED) as z:z.writestr('def/city/test.sui','city_data : city.test {}')
            data=bytearray(path.read_bytes());data[:4]=b'\0'*4;path.write_bytes(data)
            a=Archive(path);self.assertIn(b'city.test',a.read('def/city/test.sui'));a.close()
            data[30+len('def/city/test.sui')+2]^=64;path.write_bytes(data)
            a=Archive(path)
            with self.assertRaises(Exception):a.read('def/city/test.sui')
            a.close()

    def test_priority_profile_isolation_and_read_only(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder); install=root/'install';install.mkdir();home=root/'home';profile=home/'profiles'/'Australia'.encode().hex().upper()
            slot=profile/'save'/'autosave';slot.mkdir(parents=True)
            (profile/'profile.sii').write_text('SiiNunit\n{\nprofile_name: "Australia"\nmap_path: "/map/aus.mbd"\n}')
            (slot/'game.sii').write_text('SiiNunit\n{\ncompany : company.volatile.depot.charleville {\n}\n}')
            with zipfile.ZipFile(install/'def.scs','w') as z:
                z.writestr('def/cargo.sii','SiiNunit { @include "cargo/wood.sui" }')
                z.writestr('def/cargo/wood.sui','cargo_data : cargo.wood { mass: 500\nvolume: 1\nbody_types[]: curtainside }')
                z.writestr('def/city/london.sui','city_data : city.london { city_name: "London"\ncountry: uk }')
            low=root/'low.scs';high=root/'high.scs';unused=root/'not_enabled.scs'
            with zipfile.ZipFile(low,'w') as z:
                z.writestr('def/city/charleville.sui','city_data : city.charleville { city_name: "Charleville"\ncountry: australia }')
                z.writestr('def/company/depot.sui','company_permanent : company.permanent.depot { name: "Freight" }')
                for direction in ('in','out'):z.writestr('def/company/depot/'+direction+'/wood.sii','cargo_def : .wood { cargo: "cargo.wood" }')
            with zipfile.ZipFile(high,'w') as z:z.writestr('def/cargo/wood.sui','cargo_data : cargo.wood { mass: 900\nvolume: 2\nbody_types[]: curtainside }')
            with zipfile.ZipFile(unused,'w') as z:z.writestr('def/cargo/wood.sui','cargo_data : cargo.wood { mass: 99999 }')
            ctx={'profile':'Australia','map':'/map/aus.mbd','mods':[{'path':str(low)},{'path':str(high)}],'dlcs':[]}
            request={'context':ctx,'game':'ets2','game_home':str(home),'game_install':str(install)}
            hashes={p:hashlib.sha256(p.read_bytes()).hexdigest() for p in root.rglob('*') if p.is_file()}
            data=build(request)
            self.assertEqual(data['locations'],{'charleville':['depot']})
            self.assertEqual(data['cargo']['wood']['unit_kg'],900)
            self.assertNotIn('london',data['city_names'])
            self.assertEqual(data['city_positions'],{})
            self.assertEqual(data['source_context'],ctx)
            # Same profile, alternate valid SII serialization: complete build
            # must still work, without weakening identity/map checks.
            original_profile=(profile/'profile.sii').read_bytes()
            (profile/'profile.sii').write_bytes(original_profile.replace(b'"Australia"',b'Australia'))
            unquoted_hash=hashlib.sha256((profile/'profile.sii').read_bytes()).hexdigest()
            unquoted=build(request)
            self.assertEqual(unquoted['locations'],data['locations'])
            self.assertEqual(unquoted['cargo'],data['cargo'])
            self.assertEqual(hashlib.sha256((profile/'profile.sii').read_bytes()).hexdigest(),unquoted_hash)
            (profile/'profile.sii').write_bytes(original_profile.replace(b'"Australia"',b'Other'))
            with self.assertRaisesRegex(ValueError,'identity changed'):build(request)
            (profile/'profile.sii').write_bytes(original_profile)
            bad=copy.deepcopy(request);bad['context']['map']='/map/europe.mbd'
            with self.assertRaisesRegex(ValueError,'map changed'):build(bad)
            bad=copy.deepcopy(request);bad['context']['profile']='Other'
            with self.assertRaisesRegex(ValueError,'locate'):build(bad)
            for p,h in hashes.items():self.assertEqual(hashlib.sha256(p.read_bytes()).hexdigest(),h)

    def test_comments_preserve_quoted_text(self):
        text=decode_definition(b'name: "http://example" // cargo: cargo.fake\n# cargo: cargo.fake\ncargo: cargo.real')
        self.assertIn('http://example',text);self.assertNotIn('cargo.fake',text);self.assertIn('cargo.real',text)

if __name__=='__main__':unittest.main()
