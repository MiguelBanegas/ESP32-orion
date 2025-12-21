router.post("/1p2w", async (req, res) => {
  try {
    const {
      device_uid,
      ts,
      ua,
      ia,
      fa,
      pfa,
      pa,
      qa,
      sa,
      utha,
      itha,
      epa,
      eqa,
      esa,
    } = req.body;

    const device = await pool.query(
      "SELECT id FROM devices WHERE device_uid = $1",
      [device_uid]
    );

    if (device.rowCount === 0) {
      return res.status(404).json({ error: "Dispositivo no registrado" });
    }

    const device_id = device.rows[0].id;

    await pool.query(
      `INSERT INTO energy_1p2w_measurements (
        device_id, ts,
        ua, ia, fa,
        pfa, pa, qa, sa,
        utha, itha,
        epa, eqa, esa
      ) VALUES (
        $1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13,$14
      )`,
      [device_id, ts, ua, ia, fa, pfa, pa, qa, sa, utha, itha, epa, eqa, esa]
    );

    res.json({ message: "Medición 1P2W guardada correctamente" });
  } catch (err) {
    console.error(err);
    res.status(500).json({ error: "Error guardando medición" });
  }
});

return router;