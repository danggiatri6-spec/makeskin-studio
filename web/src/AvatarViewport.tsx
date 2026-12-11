import { useEffect, useRef } from "react";
import * as THREE from "three";
import { OrbitControls } from "three/examples/jsm/controls/OrbitControls.js";

type Props = {
  model: THREE.Group | null;
  textureUrl: string | null;
};

export default function AvatarViewport({ model, textureUrl }: Props) {
  const hostRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const host = hostRef.current;
    if (!host) return;

    const scene = new THREE.Scene();
    scene.background = new THREE.Color("#171c25");
    const camera = new THREE.PerspectiveCamera(35, 1, 0.01, 1000);
    camera.position.set(0, 1.1, 3.4);

    const renderer = new THREE.WebGLRenderer({ antialias: true, alpha: false });
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    renderer.outputColorSpace = THREE.SRGBColorSpace;
    host.appendChild(renderer.domElement);

    const controls = new OrbitControls(camera, renderer.domElement);
    controls.enableDamping = true;
    controls.target.set(0, 0.9, 0);

    scene.add(new THREE.HemisphereLight(0xffffff, 0x343b48, 2));
    const key = new THREE.DirectionalLight(0xffffff, 2.2);
    key.position.set(3, 5, 4);
    scene.add(key);

    const floor = new THREE.GridHelper(4, 20, 0x485364, 0x303846);
    floor.position.y = -0.01;
    scene.add(floor);

    let activeModel: THREE.Group | null = null;
    let loadedTexture: THREE.Texture | null = null;
    let disposed = false;

    if (model) {
      // Clone the hierarchy so centering/material changes never mutate the imported source model.
      activeModel = model.clone(true);
      activeModel.traverse((node) => {
        if (node instanceof THREE.Mesh) {
          const sourceMaterials = Array.isArray(node.material) ? node.material : [node.material];
          const clonedMaterials = sourceMaterials.map((material) => material.clone());
          node.material = Array.isArray(node.material) ? clonedMaterials : clonedMaterials[0];
        }
      });

      const bounds = new THREE.Box3().setFromObject(activeModel);
      const center = bounds.getCenter(new THREE.Vector3());
      const size = bounds.getSize(new THREE.Vector3());
      activeModel.position.sub(center);
      scene.add(activeModel);

      const applyMaterial = (map: THREE.Texture | null) => {
        activeModel?.traverse((node) => {
          if (!(node instanceof THREE.Mesh)) return;
          const material = new THREE.MeshStandardMaterial({
            map,
            color: map ? 0xffffff : new THREE.Color("#b8a99c"),
            roughness: 0.84,
            metalness: 0,
            side: THREE.DoubleSide,
          });
          const oldMaterials = Array.isArray(node.material) ? node.material : [node.material];
          oldMaterials.forEach((oldMaterial) => oldMaterial.dispose());
          node.material = material;
        });
      };

      if (textureUrl) {
        new THREE.TextureLoader().load(textureUrl, (texture) => {
          if (disposed) {
            texture.dispose();
            return;
          }
          loadedTexture?.dispose();
          loadedTexture = texture;
          texture.colorSpace = THREE.SRGBColorSpace;
          applyMaterial(texture);
        }, undefined, () => {
          if (!disposed) applyMaterial(null);
        });
      } else {
        applyMaterial(null);
      }

      controls.target.set(0, 0, 0);
      const largest = Math.max(size.x, size.y, size.z, 0.1);
      camera.position.set(largest * 0.15, largest * 0.2, largest * 2.7);
      camera.near = largest / 1000;
      camera.far = largest * 100;
      camera.updateProjectionMatrix();
      controls.update();
    }

    const resize = () => {
      const width = Math.max(host.clientWidth, 1);
      const height = Math.max(host.clientHeight, 1);
      camera.aspect = width / height;
      camera.updateProjectionMatrix();
      renderer.setSize(width, height, false);
    };
    const observer = new ResizeObserver(resize);
    observer.observe(host);
    resize();

    let frame = 0;
    const render = () => {
      frame = requestAnimationFrame(render);
      controls.update();
      renderer.render(scene, camera);
    };
    render();

    return () => {
      disposed = true;
      cancelAnimationFrame(frame);
      observer.disconnect();
      controls.dispose();
      loadedTexture?.dispose();
      if (activeModel) {
        scene.remove(activeModel);
        activeModel.traverse((node) => {
          if (node instanceof THREE.Mesh) {
            const materials = Array.isArray(node.material) ? node.material : [node.material];
            materials.forEach((material) => material.dispose());
          }
        });
      }
      renderer.dispose();
      renderer.domElement.remove();
    };
  }, [model, textureUrl]);

  return <div className="viewport-canvas" ref={hostRef} />;
}
