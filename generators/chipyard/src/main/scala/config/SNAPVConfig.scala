package chipyard

import org.chipsalliance.cde.config.Config

class SNAPVConfig extends Config(
  new chipyard.harness.WithSimSPIFlashModel(true) ++
  new chipyard.config.WithSPIFlash ++
  new freechips.rocketchip.subsystem.WithoutTLMonitors ++
  new chipyard.cerebras.WithCerebraS ++
  new freechips.rocketchip.rocket.WithNBigCores(1) ++
  new chipyard.config.AbstractConfig
)
