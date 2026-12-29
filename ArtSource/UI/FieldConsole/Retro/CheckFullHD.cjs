const assert = require('node:assert/strict');
const fs = require('node:fs');
const {views, textures} = require('./FullHD/Layout.json');
const {loadImage} = require('@napi-rs/canvas');
const sizes = [[1024,768],[1280,720],[1280,800],[1366,768],[1920,1080],[1920,1200],[2560,1440],[3440,1440],[3840,2160]];
const clamp = (x, low, high) => Math.min(high,Math.max(low,x));
(async () => {
  for (const [name,view] of Object.entries(views)) {
    const jpg = await loadImage('FullHD/'+name+'.jpg');
    assert.deepEqual([jpg.width,jpg.height],[1920,1080],name);
    for(const [op,id] of view.layers) if(op==='image'||op==='box') assert(fs.existsSync(textures[id].file),id);
    for (const [W,H] of sizes) {
      const scale = Math.min(W/1920,H/1080);
      const [x,y,w,h] = view.panel;
      const left = (W-1920*scale)/2 + x*scale;
      const limit = H - (view.overHud?200*scale:0);
      const top = name==='HUD' ? H-h*scale : view.overHud ? (limit-h*scale)/2 : (H-1080*scale)/2 + y*scale;
      assert(left>=-0.01 && top>=-0.01 && left+w*scale<=W+.01 && top+h*scale<=limit+.01,name);
      if(name==='HUD')assert(Math.abs(top+200*scale-H)<.01 && Math.abs(2*left+w*scale-W)<.01);
      if(name==='Context') for(const cx of [0,W]) for(const cy of [0,H]) {
        const X=clamp(cx+8*scale,0,W-w*scale), Y=clamp(cy+8*scale,0,H-h*scale);
        assert(X>=0&&Y>=0&&X+w*scale<=W+.01&&Y+h*scale<=H+.01);
      }
    }
  }
  console.log(Object.keys(views).length+' images verified, '+sizes.length+' viewports per panel');
})();
