/* eslint-disable @typescript-eslint/no-misused-promises */
// All methods are awaited, but some of the types are outdated.

import Homey from 'homey';
import { ZigBeeDevice } from 'homey-zigbeedriver';

import { CLUSTER } from 'zigbee-clusters';



export default class EspSensorDevice extends ZigBeeDevice {

  async onNodeInit({ zclNode }: { zclNode: any }): Promise<void> {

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

