import { GLView, type ExpoWebGLRenderingContext } from 'expo-gl';
import React, { useEffect, useRef, useState } from 'react';
import { StyleSheet, Text, View } from 'react-native';
import * as THREE from 'three';

import { createRenderer } from './src/createRenderer';
import { loadGlb } from './src/loadGlb';

const fox = require('./assets/Fox.glb');

function buildScene() {
  const scene = new THREE.Scene();
  scene.background = new THREE.Color(0x1d2330);
  scene.add(new THREE.HemisphereLight(0xffffff, 0x404060, 1.2));
  const sun = new THREE.DirectionalLight(0xffffff, 2.5);
  sun.position.set(3, 5, 4);
  scene.add(sun);

  const cube = new THREE.Mesh(
    new THREE.BoxGeometry(1.2, 1.2, 1.2),
    new THREE.MeshStandardMaterial({ color: 0x3fa7ff, roughness: 0.4, metalness: 0.1 }),
  );
  cube.position.set(-1.4, 0.8, 0);
  scene.add(cube);

  const ground = new THREE.Mesh(
    new THREE.CircleGeometry(4, 48),
    new THREE.MeshStandardMaterial({ color: 0x2b3345 }),
  );
  ground.rotation.x = -Math.PI / 2;
  scene.add(ground);
  return { scene, cube };
}

export default function App() {
  const [status, setStatus] = useState('Creating the GL context…');
  const frame = useRef<number | null>(null);

  useEffect(() => () => {
    if (frame.current !== null) {
      cancelAnimationFrame(frame.current);
    }
  }, []);

  const onContextCreate = (gl: ExpoWebGLRenderingContext) => {
    const renderer = createRenderer(gl);
    const { scene, cube } = buildScene();
    const camera = new THREE.PerspectiveCamera(50, gl.drawingBufferWidth / gl.drawingBufferHeight, 0.1, 100);
    camera.position.set(0, 2.2, 5.5);
    camera.lookAt(0, 0.6, 0);

    const version = gl.getParameter(gl.VERSION);
    let mixer: THREE.AnimationMixer | null = null;
    setStatus(`${version} · loading Fox.glb…`);
    loadGlb(fox)
      .then(gltf => {
        const model = gltf.scene;
        model.scale.setScalar(0.02);
        model.position.set(1.2, 0, 0);
        model.rotation.y = -Math.PI / 4;
        scene.add(model);
        mixer = new THREE.AnimationMixer(model);
        const walk = gltf.animations.find(clip => clip.name === 'Walk') ?? gltf.animations[0];
        if (walk) {
          mixer.clipAction(walk).play();
        }
        setStatus(`${version} · Fox.glb loaded`);
      })
      .catch(error => setStatus(`Fox.glb failed: ${String(error)}`));

    const timer = new THREE.Timer();
    const render = () => {
      timer.update();
      const delta = timer.getDelta();
      cube.rotation.x += delta * 0.7;
      cube.rotation.y += delta * 1.1;
      mixer?.update(delta);
      renderer.render(scene, camera);
      gl.endFrameEXP();
      frame.current = requestAnimationFrame(render);
    };
    render();
  };

  return (
    <View style={styles.container}>
      <GLView style={styles.gl} onContextCreate={onContextCreate} />
      <Text style={styles.status}>{status}</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  container: { flex: 1, backgroundColor: '#111' },
  gl: { flex: 1 },
  status: { position: 'absolute', left: 12, bottom: 12, color: '#e8ecf4', fontSize: 14 },
});
