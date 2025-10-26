#!/bin/bash -l

SETUP=${1:-classic_table}

touch index.html

cat > index.html << EOF

<!DOCTYPE html>
<html lang="en">
	<head>
		<meta charset="utf-8">
		<title>CUDA Accelerated Billiards!</title>
		<style>
			body { margin: 0; }
			canvas {display: block;}
		</style>
	</head>
	<body>
		<script type="module" src="/$SETUP.js"></script>
	</body>
</html>
EOF
    npx vite