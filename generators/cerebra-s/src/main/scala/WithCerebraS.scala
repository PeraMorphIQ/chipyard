package chipyard.cerebras

import org.chipsalliance.cde.config.{Config, Parameters}
import freechips.rocketchip.tile.OpcodeSet
import freechips.rocketchip.diplomacy.LazyModule
import freechips.rocketchip.tile.BuildRoCC

/**
 * Configuration fragment to add CerebraS as a RoCC accelerator.
 */
class WithCerebraS extends Config((site, here, up) => {
  case BuildRoCC => up(BuildRoCC) ++ Seq(
    (p: Parameters) => {
      val accel = LazyModule(new CerebraS(
        opcodes = OpcodeSet.custom0,
        nPTWPorts = 0,
        usesFPU = false
      )(p))
      accel
    }
  )
})