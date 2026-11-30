"""TfL arrivals: a tile with the next six arrivals at a London stop, counted down on the screen's own clock.

The Tessera app fetches the times (the manifest's `fetch`); this component only draws them. register_plugin() takes the
id, version, tile memory and the screen's texts from the manifest and translations/ beside this folder.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

tfl_arrivals_ns = cg.esphome_ns.namespace("tfl_arrivals")
TflArrivals = tfl_arrivals_ns.class_("TflArrivals", cg.Component)

CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(TflArrivals)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
