# GPU-Billiards
This repository contains the implementation of a GPU-accelerated particle dynamics in the form of a game of Billiards. This project was part of the course "High End Simulation in Practice" taken at Friedrich-Alexander University Erlangen-Nuremberg. The `run.sh` script is made to run on the univeristy's computer pools and thus might not work on any machine without some edits.
## Requirements
- CUDA for GPU acceleration through CUDA C++
- Nodejs to create a web app displaying the simulation
 
`package.json` includes needed dependencies for running the visualization, just run: `npm install`.  
Make sure your browser has WebGL enabled. On Firefox, go to `about:config` on your address bar, search and set `webgl.force_enabled` to `true` and `webgl.disabled` to `false`. Restart your browser to apply the changes.

## How to run the game

Three shells are needed: 
- The express server with `node server.js`.
- The three.js app with `vis_setup.sh [classic_table|huge_table]`
- The CUDA physics game, ex: `./run.sh Huber [classic_table|huge_table]`

Make sure you choose the same simulation for both the three.js app and the physics simulation

## How to run a simulation of a setup

- `./run.sh [Huber|Alex] [classic_table|huge_table] sim`
- ParaView statefile for Pool visualization: `pv_statefile_pool.pvsm`

## Credits
- Ali Kodera
- Georg Meyer
- Shamseldin Elkhatib
