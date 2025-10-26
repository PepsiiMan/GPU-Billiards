# hesp_project

## Requirements

`package.json` includes needed dependencies for running the visualization, just run: `npm install`.  
Make sure your browser has WebGL enabled. On Firefox, go to `about:config` on your address bar, search and set `webgl.force_enabled` to `true` and `webgl.disabled` to `false`. Restart your browser to apply the changes.

## How to run the game

You will need three shells: 
- The express server with `node server.js`.
- The three.js app with `vis_setup.sh [classic_table|huge_table]`
- The CUDA physics game, ex: `./run.sh Huber [classic_table|huge_table]`

Make sure you choose the simulation for both the three.js app and the physics simulation

## How to run a simulation of a setup

- `./run.sh [Huber|Alex] [classic_table|huge_table] sim`
- ParaView statefile for Pool visualization: `pv_statefile_pool.pvsm`
