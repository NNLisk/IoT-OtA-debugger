/* eslint-disable @typescript-eslint/no-misused-promises */
// All methods are awaited, but some of the types are outdated.

import Homey from 'homey';
import { ZigBeeDevice } from 'homey-zigbeedriver';

import {
  Cluster,
  CLUSTER,
  TemperatureMeasurementCluster,
  ZCLDataTypes,
} from 'zigbee-clusters';


class TraceTemperatureMeasurementCluster extends TemperatureMeasurementCluster {
  static get ATTRIBUTES() {
    return {
      ...super.ATTRIBUTES,
      traceId: { id: 0xf8f8, type: ZCLDataTypes.uint16 },
    };
  }
}

Cluster.addCluster(TraceTemperatureMeasurementCluster);


export default class EspSensorDevice extends ZigBeeDevice {

  async onNodeInit({ zclNode }: { zclNode: any }): Promise<void> {

    zclNode.endpoints[10].clusters.temperatureMeasurement.on('attr.traceId', (traceId: number) => {
      this.log('Received trace ID:', traceId);
    });

    this.registerCapability('measure_temperature', CLUSTER.TEMPERATURE_MEASUREMENT, {
      endpoint: 10,
      // reportOpts: {
      //   configureAttributeReporting: {
      //     minInterval: 5,
      //     maxInterval: 300,
      //     minChange: 10,
      //   },
      // },
    });
  }
};

