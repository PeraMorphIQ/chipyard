package chipyard

import org.chipsalliance.cde.config.Config

class SNAPVConfig extends Config(
  new freechips.rocketchip.subsystem.WithoutTLMonitors ++ // Speeds up RTL Sim by 2x
  new chipyard.cerebras.WithCerebraS ++
  new freechips.rocketchip.rocket.WithNBigCores(1) ++
  new chipyard.config.AbstractConfig
)