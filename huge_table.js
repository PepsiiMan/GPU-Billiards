import * as THREE from 'https://cdn.skypack.dev/three@0.132.2';
import { OrbitControls } from 'https://cdn.skypack.dev/three@0.132.2/examples/jsm/controls/OrbitControls.js';

// Scene setup
const scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(75, window.innerWidth / window.innerHeight, 0.1, 1000);
const renderer = new THREE.WebGLRenderer();
renderer.setSize(window.innerWidth, window.innerHeight);
document.body.appendChild(renderer.domElement);
// Orbit controls
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true; // Enable damping (inertia)
controls.dampingFactor = 0.05;
controls.screenSpacePanning = false;
controls.target.set(5,2.5,0.05)

controls.mouseButtons =
{ 
  LEFT: THREE.NONE, 
  RIGHT: THREE.MOUSE.ROTATE
};

controls.enableDamping = true; // Enable smooth camera motion
controls.dampingFactor = 0.25;
controls.minDistance = 5;
controls.maxDistance = 20;

// Pool table
const tableGeometry = new THREE.BoxGeometry(10, 5, 0.01);
const tableMaterial = new THREE.MeshStandardMaterial({ color: 0x006600 });
const table = new THREE.Mesh(tableGeometry, tableMaterial);
table.position.set(5,2.5,0.05);
scene.add(table);

// Pockets
const geometry = new THREE.CylinderGeometry( 0.05, 0.05, 0.1, 32);
const material = new THREE.MeshBasicMaterial( {color: 0x654321} );
const pocket_positions = [[0.05 ,0.05 ],[0.05 ,4.95],[5 ,0.05],[5 ,4.95],[9.95 ,0.05],[9.95 ,4.95]] 

for(let i = 0; i<pocket_positions.length;i++){
    const cylinder = new THREE.Mesh( geometry, material );
    cylinder.frustumCulled = false;
    cylinder.rotation.x += Math.PI / 2
    cylinder.position.set(pocket_positions[i][0],pocket_positions[i][1],0.05); 
    scene.add( cylinder );
}

// Balls: CUDA equivalent
const radii = 0.025;
const table_size = [ 10, 5, 0.5 ];
const object_ball_origin = [0.75 * table_size[0], 0.5 * table_size[1], radii];
const margin = 1e-6;

const ballGeometry = new THREE.SphereGeometry(0.025, 32, 32);
const cueBallMaterial = new THREE.MeshStandardMaterial({ color: 0xffffff });
const blackBallMaterial = new THREE.MeshStandardMaterial({ color: 0x000000 });
const blueBallMaterial = new THREE.MeshStandardMaterial({ color: 0x0000ff });
const redBallMaterial = new THREE.MeshStandardMaterial({ color: 0xff0000 });
const balls = [];

const cue_ball = new THREE.Mesh(ballGeometry, cueBallMaterial);
cue_ball.position.set(0.25 * table_size[0], 0.5 * table_size[1], radii);
balls.push(cue_ball);
scene.add(cue_ball);

const black_ball = new THREE.Mesh(ballGeometry, blackBallMaterial);
black_ball.position.set(0.25 * table_size[0], 0.5 * table_size[1], radii);

for (let rows = 0; rows < 55; rows++) {
    for(let i = 0; i < rows+1; i++){

        const ball = balls.length % 2 ===0 
        ? new THREE.Mesh(ballGeometry, blueBallMaterial)
        : new THREE.Mesh(ballGeometry, redBallMaterial);
    
        const x = object_ball_origin[0] + (Math.sqrt(3) * (radii + margin)) * rows;
        const y = object_ball_origin[1] - (radii + margin) * rows + (2 * (radii + margin) * i);
        const z = object_ball_origin[2];
        if (rows === Math.floor(55/2) && i == Math.floor((rows+1)/2)){
            black_ball.position.set(x, y, z)
        }
        else{
            ball.position.set(x,y,z);
            balls.push(ball);
            scene.add(ball);
        }

        
}}

balls.push(black_ball);
scene.add(black_ball);

// Lighting
const ambientLight = new THREE.AmbientLight(0xffffff, 0.5);
scene.add(ambientLight);
const pointLight = new THREE.PointLight(0xffffff, 1);
pointLight.position.set(-10, -10, -10);
pointLight.rotation.x = Math.PI / 2
scene.add(pointLight);

// Camera position
camera.position.z = -10;
camera.position.x = 5;

// Animation loop
function animate() {
    requestAnimationFrame(animate);
    controls.update(); // Update controls each frame
    fetchPositionData();
    //console.log(balls.length)
    renderer.render(scene, camera);
}
animate();

async function fetchPositionData() {
    try {
        const response = await fetch('http://localhost:3000/position');
        const data = await response.json();
        for(let i = 0; i< data.positions.length; i++){
            balls[i].position.set(data.positions[i].x,data.positions[i].y,data.positions[i].z)
        }
    } catch (error) {
        console.error('Error fetching position data:', error);
    }
}

