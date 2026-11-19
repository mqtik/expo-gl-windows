import { Image } from 'react-native';
import * as THREE from 'three';
import { GLTFLoader, type GLTF } from 'three/addons/loaders/GLTFLoader.js';
import jpeg from 'jpeg-js';
import UPNG from 'upng-js';

type DecodedImage = { width: number; height: number; data: Uint8Array };

function decodeImage(bytes: Uint8Array, mimeType: string): DecodedImage {
  if (mimeType === 'image/png') {
    const png = UPNG.decode(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength));
    return { width: png.width, height: png.height, data: new Uint8Array(UPNG.toRGBA8(png)[0]) };
  }
  if (mimeType === 'image/jpeg') {
    const image = jpeg.decode(bytes, { useTArray: true, formatAsRGBA: true });
    return { width: image.width, height: image.height, data: image.data as Uint8Array };
  }
  throw new Error(`Unsupported embedded image type ${mimeType}`);
}

function embeddedImagesAsDataTextures(parser: any) {
  parser.loadImageSource = (sourceIndex: number) => {
    const source = parser.json.images[sourceIndex];
    if (source.bufferView === undefined) {
      return Promise.reject(new Error('Only images embedded in the GLB are supported'));
    }
    return parser.getDependency('bufferView', source.bufferView).then((buffer: ArrayBuffer) => {
      const image = decodeImage(new Uint8Array(buffer), source.mimeType);
      const texture = new THREE.DataTexture(image.data, image.width, image.height, THREE.RGBAFormat);
      texture.generateMipmaps = true;
      texture.needsUpdate = true;
      return texture;
    });
  };
  return { name: 'EXPO_GL_embedded_images' };
}

function readAsset(uri: string): Promise<ArrayBuffer> {
  return new Promise((resolve, reject) => {
    const request = new XMLHttpRequest();
    request.open('GET', uri);
    request.responseType = 'arraybuffer';
    request.onload = () => resolve(request.response as ArrayBuffer);
    request.onerror = () => reject(new Error(`Could not read ${uri}`));
    request.send();
  });
}

export async function loadGlb(asset: number): Promise<GLTF> {
  const { uri } = Image.resolveAssetSource(asset);
  const data = await readAsset(uri);
  const loader = new GLTFLoader();
  loader.register(embeddedImagesAsDataTextures);
  return loader.parseAsync(data, '');
}
