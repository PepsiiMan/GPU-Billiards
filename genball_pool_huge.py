import sys
from pathlib import Path
import os
import math

#This script generates an initial layout for our particles and writes them to file

ball_rows = 55
ball_stack = 1

num_parts = 1 + (ball_rows * (ball_rows + 1) // 2) * ball_stack
print(f"Number of particles: {num_parts}")

ball_masses = 0.15
cue_ball_mass = 3 * ball_masses
ball_radii = 0.025
margin = 1e-6

table_size = ( 10., 5., 0.5 )

cue_ball_origin = (0.25 * table_size[0], 0.5 * table_size[1], ball_radii)
black_ball_origin = (0.,0.,0.)
object_balls_origin = (0.7 * table_size[0], 0.5 * table_size[1], ball_radii)

# Calculate positions for the other balls
object_ball_positions = []
for stack in range(ball_stack):
    for rows in range(ball_rows):
        for i in range(rows+1):
            x = object_balls_origin[0] + (math.sqrt(3) * (ball_radii + margin)) * rows
            y = object_balls_origin[1] - (ball_radii + margin) * rows + (2 * (ball_radii + margin) * i)
            z = object_balls_origin[2] + (2 * (ball_radii + margin) * stack)
            if stack == ball_stack//2 and rows == ball_rows//2 and i == (rows+1)//2:
                black_ball_origin = (x, y, z)
            else:
                object_ball_positions.append((x, y, z))
object_ball_positions.append(black_ball_origin)

with open(f"ball_setups/setup_pool_huge", mode = "w") as setup:
    setup.write(f"BALLS {num_parts}\n")
    # Write positions
    setup.write("POSITIONS\n")
    # Cue Ball
    setup.write('{:.6f}'.format(cue_ball_origin[0]) + " " + '{:.6f}'.format(cue_ball_origin[1])+ " " + '{:.6f}'.format(cue_ball_origin[2]) + "\n")
    # Object Balls
    for pos in object_ball_positions:
        setup.write('{:.6f}'.format(pos[0]) + " " + '{:.6f}'.format(pos[1])+ " " + '{:.6f}'.format(pos[2]) + "\n")

    # Write Velocities
    setup.write("VELOCITIES\n")
    # Cue Ball
    x, y, z = round(4.5, 6), round(0., 6), round(0., 6)
    setup.write('{:.6f}'.format(x) + " " + '{:.6f}'.format(y)+ " " + '{:.6f}'.format(z) + "\n")
    # Object Balls
    for _ in range(num_parts - 1):
        x, y, z = round(0., 6), round(0., 6), round(0., 6)
        setup.write('{:.6f}'.format(x) + " " + '{:.6f}'.format(y)+ " " + '{:.6f}'.format(z) + "\n")

    # Write masses
    setup.write("MASSES\n")
    setup.write('{:.6f}'.format(cue_ball_mass) + "\n")
    for _ in range(num_parts-1):
        setup.write('{:.6f}'.format(ball_masses) + "\n")

    # Write radii
    setup.write("RADII\n")
    for _ in range(num_parts):
        setup.write('{:.6f}'.format(ball_radii) + "\n")
