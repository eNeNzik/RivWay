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
// Pruning can discard an entire projector as an isolated small island.
// Check both physical sides rather than relying on the combined count.
function lampPair(indices,sign) {
    let sides=0;
    for(let i=0;i<indices.length;i+=3) {
        const a=indices[i]*3,b=indices[i+1]*3,c=indices[i+2]*3;
        if((p[a]+p[b]+p[c])*sign<=3) continue;
        const y=p[a+1]+p[b+1]+p[c+1];
        if(y<-.3) sides|=1;
        if(y>.3) sides|=2;
        if(sides===3) return true;
    }
    return false;
}
for (const [lod,budget] of [124000,45000,14000,4200].entries()) {
    const blocks=[];
    let first=0;
    for (const [id,size,optical] of sizes) {
        const group=ix.subarray(first,first+size);
        first+=size;
        const proportion=Math.min(1,budget*3/ix.length);
        const target=3*Math.max(6,Math.ceil(proportion*size/3));
        let out=group;
        if(target<size && !(optical && lod<2)) {
            [out]=opt.simplify(group,p,3,target,[.002,.006,.018,.04][lod],['Prune']);
            if (lod>0 && out.length>target*1.6 && out.length>600) {
                const [reduced]=opt.simplifySloppy(group,p,3,null,target,.04);
                if(reduced.length>target*.45) out=reduced;
            }
            if((id===3 || id===4) && !lampPair(out,id===3 ? -1 : 1)) {
                [out]=opt.simplify(group,p,3,Math.min(size,Math.max(144,target)),.012);
            }
        }
        blocks.push(new Uint32Array([id,out.length]),out);
    }
    fs.writeFileSync(dir+'/'+lod+'.bin',Buffer.concat(blocks.map(d=>Buffer.from(d.buffer,d.byteOffset,d.byteLength))));
}
