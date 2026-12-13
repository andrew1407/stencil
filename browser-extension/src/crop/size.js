// The crop page's W × H fields (lib/image/cropSizeFields.js) over its state, with the orientation word and the
// picture's own size beside them. Browser twin: ui/modal/cropModal.js (#crop-dims).
import { roundRect } from '../lib/image/cropGeometry.js';
import { wireCropSizeFields } from '../lib/image/cropSizeFields.js';

export const createCropSize = ({ state, aspect, onSized }) => {
  const orient = document.getElementById('crop-size-orient');
  const source = document.getElementById('crop-size-source');
  const fields = wireCropSizeFields({
    width: document.getElementById('crop-size-w'),
    height: document.getElementById('crop-size-h'),
    read: () => ({ rect: state.crop, aspect: aspect(), iw: state.imgW, ih: state.imgH }),
    apply: (rect) => { state.crop = roundRect(rect, state.imgW, state.imgH); onSized(); },
  });
  const render = () => {
    fields.render();
    orient.textContent = state.landscape ? 'Landscape' : 'Portrait';
    source.textContent = `${state.imgW}×${state.imgH}`;
  };
  return { render };
};
