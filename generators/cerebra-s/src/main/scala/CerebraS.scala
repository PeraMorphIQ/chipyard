package chipyard.cerebras

import sys.process._
import scala.io.Source

import chisel3._
import chisel3.util._
import chisel3.experimental.IntParam
import org.chipsalliance.cde.config.Parameters
import freechips.rocketchip.diplomacy._
import freechips.rocketchip.rocket.{PRV, M_SZ}
import freechips.rocketchip.tile._
import freechips.rocketchip.util._

/**
 * LazyModule wrapper
 * This connects the accelerator to the RoCC interface
 */
class CerebraS(opcodes: OpcodeSet, nPTWPorts: Int = 0, usesFPU: Boolean = false)
    (implicit p: Parameters) extends LazyRoCC(opcodes, nPTWPorts, usesFPU) {

  override lazy val module = new CerebraSModuleImpl(this)
}

/**
 * Module implementation that instantiates the Verilog blackbox
 */
class CerebraSModuleImpl(outer: CerebraS)
    (implicit p: Parameters)
    extends LazyRoCCModuleImp(outer)
    with RequireSyncReset
    with HasCoreParameters {

  val blackbox = {
    val roccIo = io
    Module(
      new BlackBox(Map(
        "xLen" -> IntParam(xLen),
        "PRV_SZ" -> IntParam(PRV.SZ),
        "coreMaxAddrBits" -> IntParam(coreMaxAddrBits),
        "dcacheReqTagBits" -> IntParam(roccIo.mem.req.bits.tag.getWidth),
        "M_SZ" -> IntParam(M_SZ),
        "mem_req_bits_size_width" -> IntParam(roccIo.mem.req.bits.size.getWidth),
        "coreDataBits" -> IntParam(coreDataBits),
        "coreDataBytes" -> IntParam(coreDataBytes),
        "paddrBits" -> IntParam(paddrBits),
        "vaddrBitsExtended" -> IntParam(vaddrBitsExtended),
        "FPConstants_RM_SZ" -> IntParam(FPConstants.RM_SZ),
        "fLen" -> IntParam(fLen),
        "FPConstants_FLAGS_SZ" -> IntParam(FPConstants.FLAGS_SZ)
      )) with HasBlackBoxPath {

        val io = IO(new Bundle {
          val clock = Input(Clock())
          val reset = Input(Reset())
          val rocc = chiselTypeOf(roccIo)
        })

        private val chipyardDir = System.getProperty("user.dir")
        private val py = s"$chipyardDir/generators/cerebra-s/scripts/flatten_rtl.py"
        private val top = s"$chipyardDir/generators/cerebra-s/src/main/resources/vsrc/Neuromorphic-Accelerator/rtl/blackbox/blackbox.v"
        private val out = s"$chipyardDir/generators/cerebra-s/src/main/resources/vsrc/CerebraS.v"
        private val simStub = s"$chipyardDir/generators/cerebra-s/src/main/resources/vsrc/CerebraSSimStubs.v"
        private val cmd = Seq("python3", py, "--top", top, "--out", out)
        require(cmd.! == 0, s"Failed to flatten CerebraS RTL with command: ${cmd.mkString(" ")}")

        private val weightResEnabled = {
          val src = Source.fromFile(out)
          try src.mkString.contains("`define WEIGHT_RES")
          finally src.close()
        }

        override def desiredName: String = "CerebraSBlackBox"
        addPath(out)
        if (weightResEnabled) {
          // Keep WEIGHT_RES enabled for power-analysis flows, but provide a simulation fallback.
          addPath(simStub)
        }
      }
    )
  }

  // Connect clock and reset
  blackbox.io.clock := clock
  blackbox.io.reset := reset

  // Connect RoCC interface
  blackbox.io.rocc.cmd <> io.cmd
  io.resp <> blackbox.io.rocc.resp
  io.mem <> blackbox.io.rocc.mem
  io.busy := blackbox.io.rocc.busy
  io.interrupt := blackbox.io.rocc.interrupt
  blackbox.io.rocc.exception := io.exception
  io.ptw <> blackbox.io.rocc.ptw
  io.fpu_req <> blackbox.io.rocc.fpu_req
  blackbox.io.rocc.fpu_resp <> io.fpu_resp
}