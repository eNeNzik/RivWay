// Run by source_mesh.py. Collapse within each finish, without averaging lamp,
// paint or glazing channels across their shared borders.
import fs from 'node:fs';
import {pathToFileURL} from 'node:url';
const [dir, library] = process.argv.slice(2);
const {MeshoptSimplifier: opt} = await import(pathToFileURL(library));
await opt.ready;
const floats = name => new Float32Array(fs.readFileSync(dir+'/'+name).buffer);
const p = floats('xyz.bin');
const input = fs.readFileSync(dir+'/indices.bin');
const ix = new Uint32Array(input.buffer,input.byteOffset,input.length/4);
const sizes = JSON.parse(fs.readFileSync(dir+'/groups.json'));
for (const [lod,budget] of [124000,45000,14000,4200].entries()) {
    const blocks=[];
    let first=0;
    for (const [id,size] of sizes) {
        const group=ix.subarray(first,first+size);
        first+=size;
        const proportion=Math.min(1,budget*3/ix.length);
        const target=3*Math.max(6,Math.ceil(proportion*size/3));
        let out=group;
        if(target<size) {
            [out]=opt.simplify(group,p,3,target,[.002,.006,.018,.04][lod],['Prune']);
            if (lod>0 && out.length>target*1.6 && out.length>600) {
                const [reduced]=opt.simplifySloppy(group,p,3,null,target,.04);
                if(reduced.length>target*.45) out=reduced;
            }
        }
        blocks.push(new Uint32Array([id,out.length]),out);
    }
    fs.writeFileSync(dir+'/'+lod+'.bin',Buffer.concat(blocks.map(d=>Buffer.from(d.buffer,d.byteOffset,d.byteLength))));
}
