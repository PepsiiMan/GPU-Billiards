const express = require('express');
const app = express();
const port = 3000;

const cors = require("cors");

let spherePosition = { x: 0, y: 0, z: 0 };

app.use(express.json());
app.use(cors());

app.post('/update-position', (req, res) => {
  spherePosition = req.body;
  // Messages for debugging
  // console.log('Position updated:', spherePosition);
  res.sendStatus(200);
});

app.get('/position', (req, res) => {
  res.json(spherePosition);
});

app.listen(port, () => {
  console.log(`Server listening at http://localhost:${port}`);
});